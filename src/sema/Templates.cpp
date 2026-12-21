// sema::Templates - see Templates.h.

#include "Templates.h"
#include "ConstArith.h"
#include "Typing.h"
#include "../parser/Parser.h"
#include "../parser/ParserInternal.h"
#include "../Source.h"

#include <functional>
#include <cctype>
#include <climits>
#include <cstdlib>
#include <algorithm>

namespace sema {

// A type as a specialization's key spells it: describe() writes an enumeration as the int it is
// held in, and `Box<Rank>` would be `Box<int>` - one class for two (M1, `std::vector<Rank>`).
static std::string keySpelling(const Type *t) {
    if (t->unqualified() != t)
        return t->isPointer() ? keySpelling(t->unqualified()) + " const" : "const " + keySpelling(t->unqualified());
    if (t->isEnumeration()) return "enum " + t->enumTag();
    if (t->isPointer() && !t->pointee()->isFunction()) return keySpelling(t->pointee()) + " *";
    if (t->kind() == Kind::DependentMember) return keySpelling(t->pointee()) + "::" + t->tag();     // `table::iterator` by its owner
    if (t->kind() == Kind::LValueRef) return keySpelling(t->referent()) + " &";
    if (t->kind() == Kind::RValueRef) return keySpelling(t->referent()) + " &&";
    return t->describe();
}

// R5-a's census of a refused body: every node kind it holds, the kinds refused by kind among them (R5-g: `?:` is a shape),
// and - with none of those - the door's first reason, which `m8r5a-kind.sh` maps to its kind. Counts only; nothing is made.
static std::map<std::string, long> bodyKinds;
static void bodyHolds(const syntax::Tree &st, syntax::NodeId body, const std::string &door, const std::string &why) {
    typedef syntax::Kind K;
    std::set<std::string> held, byKind;
    for (std::vector<syntax::NodeId> work(1, body); !work.empty(); ) {
        const syntax::NodeId id = work.back();
        work.pop_back();
        const syntax::Node n = st.node(id);
        for (std::uint32_t c = 0; c < n.count; c++) work.push_back(st.child(id, c));
        held.insert(syntax::kindName(n.kind));
        const bool refused = n.kind == K::StringLit || n.kind == K::WordLit || n.kind == K::Sizeof || n.kind == K::New || n.kind == K::Delete ||
            n.kind == K::Throw || n.kind == K::Lambda || n.kind == K::Other || n.kind == K::Switch || n.kind == K::Case || n.kind == K::Default ||
            n.kind == K::Goto || n.kind == K::Label || n.kind == K::Try || n.kind == K::Catch || n.kind == K::Typedef || n.kind == K::MemInit;
        if (refused) byKind.insert(syntax::kindName(n.kind));
    }
    for (const std::string &k : held) bodyKinds["holds|" + door + ": " + k]++;
    for (const std::string &k : byKind) bodyKinds["holds by kind|" + door + ": " + k]++;
    if (byKind.size() == 1) bodyKinds["alone by kind|" + door + ": " + *byKind.begin()]++;
    if (byKind.empty()) bodyKinds["none by kind|" + door + ": " + why]++;
    bodyKinds["refused|" + door]++;
}

static bool unionType(const Type *t) { return t->kind() == Kind::Union; }

// Every base of `cls` that is a specialization of `name`, at any depth - of any template for a pattern's `C<T>`.
static void basesNamed(const Type *cls, const std::string &name, std::vector<const Type *> *out) {
    int tt;
    for (const Type::BaseSpec &b : cls->unqualified()->bases()) {
        const Type *t = b.type->unqualified();
        if (t->isSpecialization() && (t->templateName() == name || ttRefName(name, &tt))) out->push_back(t);
        basesNamed(t, name, out);
    }
}

// **The parameters are bound to the argument list, and the tables are put back
// exactly as they were.** A type parameter becomes a type name and a non-type one
// an enumerator, which is what makes `T x` and `int a[N]` read with no new path.
void Templates::bindTemplateParameters(const std::vector<TemplateParam> &params,
                                    const std::vector<const Type *> &binding,
                                    const std::vector<long long> &values,
                                    const Packs &packs,
                                    std::vector<Shadow> *undo) {
    bool standIn = false;     // R0: a parameter bound to a parameter is a pattern's read
    for (std::size_t i = 0; substitute_ && i < binding.size(); i++) standIn = standIn || (binding[i] != nullptr && binding[i]->kind() == Kind::TemplateParam);
    reentered("bind", standIn, params.empty() ? static_cast<std::size_t>(-1) : params[0].pos);
    for (std::size_t i = 0; i < params.size(); i++) {
        const TemplateParam &p = params[i];
        Shadow s;
        s.name = p.name;
        s.isType = p.type == nullptr;
        // **A pack is not a type name.** Nothing may write `Ts` on its own;
        // what reads it is `Ts...` and `sizeof...(Ts)`, and both want the
        // list rather than a type standing for it.
        if (p.isPack) {
            s.isPack = true;
            auto had = p_.packs_.find(p.name);
            if (had != p_.packs_.end()) {
                s.had = true;
                s.hadPack = had->second;
            }
            PackBinding pb;
            // **A non-type pack is a list of values**, its type the written one or T's binding for `T... Vs`.
            pb.isValue = p.type != nullptr;
            if (pb.isValue) pb.valueType = Parser::paramTypeIn(p, binding);
            if (i < binding.size() && binding[i] != nullptr &&
                binding[i]->kind() == Kind::TemplateParam) {
                pb.types.push_back(binding[i]);       // reading a pattern
                if (pb.isValue) pb.values.push_back(0);
            } else if (i < packs.size()) {
                pb.types = packs[i];
                pb.values = packs[i].values;
            }
            p_.packs_[p.name] = pb;
            undo->push_back(s);
            continue;
        }
        // **A template template parameter is an entry in `templates_` under its own name**: the
        // argument's declaration, so `C<int>` reads as `Box<int>` with nothing taught to any use; in
        // a pattern a stand-in `$TT<i>` with the parameter's own list, so `C<T>` reads as a pattern.
        if (p.isTemplate) {
            s.isTemplate = true;
            auto had = templates_.find(p.name);
            if (had != templates_.end()) { s.hadTemplate = true; s.hadDecl = had->second; }
            const Type *b = i < binding.size() ? binding[i] : nullptr;
            if (b != nullptr && b->kind() == Kind::TemplateParam) {
                TemplateDecl stand;
                stand.name = "$TT" + std::to_string(b->length());
                stand.params = p.inner;
                stand.isClass = true;
                stand.ttParam = static_cast<int>(b->length());
                templates_[p.name] = stand;
            } else if (b != nullptr && b->isTemplateName() && p_.findTemplate(b->templateName()) != templates_.end()) {
                templates_[p.name] = p_.findTemplate(b->templateName())->second;
            } else {
                p_.src_.fail(p.pos, "'" + p.name + "' is a template template parameter and this binds "
                                 "it to no template");
            }
            undo->push_back(s);
            continue;
        }
        if (s.isType) {
            auto it = p_.lookup_.typedefIndex_.find(p.name);
            if (it != p_.lookup_.typedefIndex_.end()) { s.had = true; s.was = it->second; }
            p_.lookup_.typedefIndex_[p.name] = p_.lookup_.typedefs_.size();
            p_.lookup_.typedefs_.push_back(TypedefName{ p.name, binding[i] });
            p_.boundTypeParams_[p.name]++;
        } else if (i < binding.size() && binding[i] != nullptr &&
                   binding[i]->kind() == Kind::TemplateParam) {
            // **A non-type parameter read as a pattern**, the same signal a
            // pack uses: its binding is a Kind::TemplateParam rather than a
            // value, so a bare `V<N>` reads as a reference to N.
            s.isParamRef = true;
            auto it = p_.nonTypePatternParams_.find(p.name);
            if (it != p_.nonTypePatternParams_.end()) {
                s.hadParamRef = true; s.paramRefWas = it->second;
            }
            p_.nonTypePatternParams_[p.name] = binding[i]->length();
            // The concrete value, as a second undo entry so both are restored.
            Shadow ev;
            ev.name = p.name;
            ev.isType = false;
            auto en = p_.lookup_.enumIndex_.find(p.name);
            if (en != p_.lookup_.enumIndex_.end()) { ev.had = true; ev.was = en->second; }
            p_.lookup_.enumIndex_[p.name] = p_.lookup_.enums_.size();
            EnumConst read{ p.name, values[i] };
            read.valueDependent = true;
            const Type *pt = Parser::paramTypeIn(p, binding);     // its declared type, as a value's below ([temp.param]/5)
            if (pt != nullptr && pt->isInteger()) read.type = pt->unqualified();
            p_.lookup_.enums_.push_back(read);
            p_.boundValueParams_[p.name]++;
            undo->push_back(ev);
        } else {
            // **A value hides a pattern's parameter of the same name**: `Mx<3, 3>` built while a pattern
            // with an `N` of its own is read sees its own `N` as 3, not the pattern's.
            auto ref = p_.nonTypePatternParams_.find(p.name);
            if (ref != p_.nonTypePatternParams_.end()) {
                Shadow pr;
                pr.name = p.name;
                pr.isType = false;
                pr.isParamRef = true;
                pr.hadParamRef = true;
                pr.paramRefWas = ref->second;
                p_.nonTypePatternParams_.erase(ref);
                undo->push_back(pr);
            }
            auto it = p_.lookup_.enumIndex_.find(p.name);
            if (it != p_.lookup_.enumIndex_.end()) { s.had = true; s.was = it->second; }
            p_.lookup_.enumIndex_[p.name] = p_.lookup_.enums_.size();
            EnumConst e{ p.name, values[i] };
            // [temp.param]/5: a non-type parameter is a prvalue of its declared type - an enumeration,
            // `unsigned`, `unsigned long long` - and not an int.
            const Type *pt = Parser::paramTypeIn(p, binding);
            if (pt != nullptr && pt->isInteger()) e.type = pt->unqualified();
            e.paramType = pt;
            p_.lookup_.enums_.push_back(e);
            p_.boundValueParams_[p.name]++;
        }
        undo->push_back(s);
    }
}

void Templates::unbindTemplateParameters(const std::vector<Shadow> &undo) {
    for (std::size_t k = undo.size(); k-- > 0; ) {
        const Shadow &s = undo[k];
        if (s.isPack) {
            if (s.had) p_.packs_[s.name] = s.hadPack;
            else       p_.packs_.erase(s.name);
            continue;
        }
        if (s.isTemplate) {
            if (s.hadTemplate) templates_[s.name] = s.hadDecl;
            else               templates_.erase(s.name);
            continue;
        }
        if (s.isType) {
            if (s.had) p_.lookup_.typedefIndex_[s.name] = s.was;
            else       p_.lookup_.typedefIndex_.erase(s.name);
            if (--p_.boundTypeParams_[s.name] <= 0) p_.boundTypeParams_.erase(s.name);
        } else if (s.isParamRef) {
            if (s.hadParamRef) p_.nonTypePatternParams_[s.name] = s.paramRefWas;
            else               p_.nonTypePatternParams_.erase(s.name);
        } else {
            if (s.had) p_.lookup_.enumIndex_[s.name] = s.was;
            else       p_.lookup_.enumIndex_.erase(s.name);
            if (--p_.boundValueParams_[s.name] <= 0) p_.boundValueParams_.erase(s.name);
        }
    }
}

// What a template template parameter is bound to by a specialization: its template's stand-in, or
// - while two patterns are ordered against each other - the other pattern's own parameter.
const Type *Templates::templateOf(const Type *spec) const {
    int tt;
    if (ttRefName(spec->templateName(), &tt)) return p_.types_.templateParam(tt);
    return p_.templateNameTypeOf(templates_.find(spec->templateName())->second);
}

// **The rule is clang's, which takes P0522 as a defect report under -std=c++11** (C++11's letter is
// an exact match): a pack of types on either side stands for every type parameter the other has
// left, each other parameter wants one of its kind, and what the argument has over needs a default.
bool Templates::templateTemplateMatches(const std::vector<TemplateParam> &param,
                                     const std::vector<TemplateParam> &arg, std::string *why,
                                     std::size_t *at) {
    std::size_t a = 0;
    for (std::size_t p = 0; p < param.size(); p++) {
        const bool packHere = param[p].isPack, packThere = a < arg.size() && arg[a].isPack;
        if (packHere || packThere) {
            const std::vector<TemplateParam> &rest = packHere ? arg : param;
            for (std::size_t k = packHere ? a : p; k < rest.size(); k++)
                if (rest[k].type != nullptr || rest[k].isTemplate) {
                    *why = "a pack of types cannot stand for the " +
                           std::string(rest[k].isTemplate ? "template" : "non-type") + " parameter '" +
                           rest[k].name + "'";
                    *at = packHere ? param[p].namePos : rest[k].namePos;
                    return false;
                }
            return true;
        }
        if (a >= arg.size()) {
            *why = "it has " + std::to_string(arg.size()) + " template parameter(s) and the parameter's list has " +
                   std::to_string(param.size());
            return false;
        }
        const TemplateParam &P = param[p], &A = arg[a++];
        // A kind mismatch is reported where clang reports it: at the parameter of the list.
        if (P.isTemplate != A.isTemplate || (P.type == nullptr) != (A.type == nullptr)) {
            *why = "its parameter '" + A.name + "' is " +
                   (A.isTemplate ? "a template" : A.type != nullptr ? "a non-type" : "a type") +
                   " parameter where the parameter's list has " +
                   (P.isTemplate ? "a template" : P.type != nullptr ? "a non-type" : "a type") + " one";
            *at = P.namePos;
            return false;
        }
        if (P.isTemplate && !templateTemplateMatches(P.inner, A.inner, why, at)) return false;
    }
    for (; a < arg.size(); a++)
        if (!arg[a].isPack && arg[a].defBegin == 0) {
            *why = "its parameter '" + arg[a].name + "' has no default, and the parameter's list gives it nothing";
            return false;
        }
    return true;
}

std::vector<TemplateArg> Templates::argumentsFromBinding(
    const std::vector<TemplateParam> &params, const std::vector<const Type *> &binding,
    const std::vector<long long> &values, const Packs &packs) const {
    std::vector<TemplateArg> args;
    for (std::size_t i = 0; i < binding.size() && i < params.size(); i++) {
        TemplateArg a;
        if (params[i].type != nullptr && !params[i].isPack) {
            a.isType = false; a.type = Parser::paramTypeIn(params[i], binding); a.value = values[i];
        } else if (params[i].isPack) {
            a.isType = true; a.isPack = true; a.pack = packs[i];
            if (params[i].type != nullptr) {
                a.packIsValue = true; a.packValues = packs[i].values; a.type = Parser::paramTypeIn(params[i], binding);
            }
        } else {
            a.isType = true; a.type = binding[i]; a.isTemplate = params[i].isTemplate;
        }
        args.push_back(a);
    }
    return args;
}

std::string Templates::specializationKey(const std::string &name,
                                      const std::vector<TemplateArg> &args) const {
    std::string key = name + "<";
    for (std::size_t i = 0; i < args.size(); i++) {
        if (i > 0) key += ",";
        if (args[i].isPack) {
            key += "{";
            for (std::size_t k = 0; k < args[i].pack.size(); k++) {
                if (k > 0) key += ",";
                // A pattern's `Ns...` is keyed as the expansion, apart from a pack of the one type `T`.
                if (args[i].expandsParam >= 0) key += "$T" + std::to_string(args[i].expandsParam) + "...";
                else if (args[i].packIsValue && args[i].pack[k]->kind() == Kind::TemplateParam)
                    key += "$P" + std::to_string(args[i].pack[k]->length());
                else if (args[i].packIsValue) key += std::to_string(args[i].packValues[k]);
                else if (args[i].pack[k]->kind() == Kind::TemplateParam)
                    key += "$T" + std::to_string(args[i].pack[k]->length());
                else key += keySpelling(args[i].pack[k]);
            }
            key += "}";
        }
        else if (args[i].expr != nullptr) key += "$X" + args[i].expr->key;
        else if (args[i].isParam)
            // A non-type parameter reference - `V<N>` in a pattern - keyed by
            // which parameter, or `V<N>` and `V<M>` would be one type.
            key += "$P" + std::to_string(args[i].paramIndex);
        else if (!args[i].isType) key += std::to_string(args[i].value);
        // A pattern's argument is a template parameter, and describe() would
        // put a space in a tag every table is keyed by.
        else if (args[i].type->kind() == Kind::TemplateParam)      // `pair<const $T0,$T1>` is not `pair<$T0,$T1>`
            key += std::string(args[i].type->unqualified() == args[i].type ? "" : args[i].type->isConst() ? "const " : "volatile ") +
                   "$T" + std::to_string(args[i].type->length());
        // A template named as an argument: `Holder<Box,int>`, the name as written.
        else if (args[i].isTemplate)
            key += args[i].type->templateNamespace() + args[i].type->templateName();
        else key += keySpelling(args[i].type);
    }
    return key + ">";
}

// **A body cannot be written where the call is**, so every specialization is
// recorded and the definitions replayed afterwards, to a fixed point. And whether
// anything under this key was chosen by a call, which gates every body it holds.
bool Templates::memberIsUsed(const std::string &key) const {
    const std::vector<std::size_t> *set = p_.lookup_.overloadsOf(key);
    for (std::size_t k = 0; set != nullptr && k < set->size(); k++)
        if (p_.lookup_.functions_[(*set)[k]].used) return true;
    return false;
}

static bool overParameters(const std::string &tag);

Templates::Substitution Templates::substitute(const Substituted &s, const Type *t, Ids ids) const {
    return substituteIn(s, t, ids == Made ? Declared : ids, nullptr, static_cast<std::size_t>(-1));
}

Templates::Substitution Templates::substitute(const Substituted &s, const Type *t, At at) {
    return substituteIn(s, t, Made, this, at.pos);
}

// A door's type under `s`, an id over the parameters made at first need where the read stands (R1, lane m8r1f).
Templates::Substitution Templates::need(const Substituted &s, const Type *t) {
    return substitute(s, t, At{p_.at_});
}
Templates::Substitutions Templates::need(const Substituted &s, const std::vector<const Type *> &params) {
    return substitute(s, params, At{p_.at_});
}

// The kernel's one recursion: each of `from` is `to` under any declarator, a member type through its class, a function's
// parameters through the list form (a pack one per member); a leaf over the parameters `s` does not map is the failure named.
// Made is carried under every declarator and asks the map first, as Mapped does; the cv is stripped before either.
Templates::Substitution Templates::substituteIn(const Substituted &s, const Type *t, Ids ids, Templates *maker, std::size_t pos) const {
    Substitution r = { t, nullptr, nullptr };
    if (t == nullptr) return r;
    const Ids below = maker != nullptr ? Made : ids == Keyed || ids == Pattern ? ids : Mapped;
    if (ids == Declared && readId(t, nullptr, nullptr)) return specializationIn(s, t, maker, pos);
    if (t->unqualified() != t) {
        r = substituteIn(s, t->unqualified(), below, maker, pos);
        if (!r.type->isReference()) r.type = p_.types_.withConst(r.type);        // [dcl.ref]/1: `const T` with T = U & is U &
        return r;
    }
    for (std::size_t k = 0; k < s.from.size(); k++)
        if (t == s.from[k]) { r.type = s.to[k]; return r; }
    for (std::size_t k = 0; k < s.needed.size(); k++)
        if (t == s.needed[k].first) { r.type = s.needed[k].second; return r; }
    if ((ids == Made || ids == Pattern) && readId(t, nullptr, nullptr)) return specializationIn(s, t, maker, pos, ids == Pattern);
    if (ids == Pattern && t->kind() == Kind::PackExpansion) {     // 3R-h: `_Args &&...`, its own pack kept a pattern's
        r = substituteIn(s, t->pointee(), Pattern, maker, pos);
        r.type = p_.types_.packExpansion(r.type);
        return r;
    }
    // Keyed: a read id the map lacks is the program's class by its key (one made at first need included), never made here.
    if (ids == Keyed && readPartials_.count(t) == 0 && readId(t, nullptr, nullptr)) {
        const Substitution d = specializationIn(s, t, nullptr, pos);
        if (d.carried() && d.type->isStructOrUnion() && !p_.dependentType(d.type) && readIds_.count(d.type) == 0 && !overParameters(d.type->tag()))
            return d;
    }
    const int bound = t->isArray() ? t->boundParam() : -1;
    if (t->isPointer() || (t->isArray() && bound < 0)) {
        r = substituteIn(s, t->pointee(), below, maker, pos);
        r.type = t->isPointer() ? p_.types_.pointerTo(r.type) : p_.types_.arrayOf(r.type, t->length());
        return r;
    }
    if (bound >= 0 && static_cast<std::size_t>(bound) < s.values.size() && s.values[bound] > 0) {     // a class read's `T a[N]`
        r = substituteIn(s, t->pointee(), below, maker, pos);
        r.type = p_.types_.arrayOf(r.type, s.values[bound]);
        return r;
    }
    if (t->isReference()) {
        r = substituteIn(s, t->referent(), below, maker, pos);
        const Type *u = r.type;
        if (u->isReference()) r.type = t->isRValueReference() ? u : p_.types_.referenceTo(u->referent());   // [dcl.ref]/6
        else r.type = t->isRValueReference() ? p_.types_.rvalueReferenceTo(u) : p_.types_.referenceTo(u);
        return r;
    }
    if (t->kind() == Kind::DependentMember) {     // `X<T>::m`: X<U> by its key (a cleared shallow by its kept id), m as memberTypeWalk finds it
        const bool id = readId(t->pointee(), nullptr, nullptr);
        const Substitution o = substituteIn(s, t->pointee(), id ? (ids == Made ? Made : Declared) : below, maker, pos);
        // R5 (m8r5e28): a pattern's `enable_if<C<F, X<T> >::value>::type` over its own parameters stays a member of the id Pattern lays,
        // as does `ratio_divide<Period2, Period>::type` the binding's step leaves over them (chrono:52)
        const Substitution k = ids == Pattern && id && !o.carried() ? substituteIn(s, t->pointee(), Pattern, maker, pos) : o;
        if (ids == Pattern && id && k.carried() && k.type != nullptr && p_.dependentType(k.type))
            return Substitution{ p_.types_.dependentMember(k.type, t->tag()), nullptr, nullptr };
        const Type *m = (id && !o.carried()) || o.type == nullptr || p_.dependentType(o.type) || !o.type->isStructOrUnion()
                        ? nullptr : p_.lookup_.lookupInClass(o.type, t->tag());
        if (m != nullptr) r.type = m;
        else r.why = o.type != nullptr && o.type->isStructOrUnion() && !p_.dependentType(o.type) && (!id || o.carried())
                     ? "a member type its class lacks" : "a member type whose class the binding does not carry";
        if (m == nullptr) r.at = t;
        return r;
    }
    if (bound >= 0) r.why = "an array bound over a non-type parameter the binding gives no value";
    else if (t->kind() == Kind::TemplateParam) r.why = "a template parameter the binding does not carry";
    else if (!t->isFunction() && (p_.dependentType(t) || readIds_.count(t) != 0 || t->kind() == Kind::PackExpansion))
        r.why = "a type over the parameters the binding does not carry";
    if (r.why != nullptr) r.at = t;
    if (bound >= 0 || !t->isFunction()) return r;
    r = substituteIn(s, t->returns(), below, maker, pos);
    const Substitutions params = substituteList(s, t->params(), maker, pos, below);
    if (r.carried()) r.why = params.why, r.at = params.at;
    r.type = p_.types_.functionType(r.type, params.types, t->isVariadicFn());
    return r;
}

// The id step: `X<$T0>` under `s`, the specialization the program declared by its key; where none is and `maker` is given, made
// through makeClass as the class door makes it (makeId). Failure names an argument the binding does not carry, or no class.
// At Made a partial's read class is no id (`array<$T0>`, its own parameters, not `array<$T0,0>`): the map's (readStands) or none.
Templates::Substitution Templates::specializationIn(const Substituted &s, const Type *o, Templates *maker, std::size_t pos, bool pattern) const {
    Substitution r = { o, nullptr, o };
    std::string name;
    std::vector<TemplateArg> args;
    if (maker != nullptr && readPartials_.count(o) != 0) {
        r.why = "a partial's read class, which the binding does not carry";
        return r;
    }
    bool id = idUnder(s, o, &name, &args), raw = false;
    int tt = -1;     // `C<U>`, C the class's template template parameter and U its own: the bound template's id as written
    if (!id && pattern && readId(o, &name, &args) && ttRefName(name, &tt) && s.templates.count(tt) != 0 && templates_.count(s.templates.at(tt)) != 0) {
        name = s.templates.at(tt);
        raw = id = templates_.at(name).params.size() == args.size() && !args.empty() && !templates_.at(name).params.back().isPack;
    }
    std::vector<TemplateArg> own = args;     // 3R-h: an id over the member template's own parameters is the replay's shallow one
    if (id && pattern && maker == nullptr && templates_.count(name) != 0 && patternArgs(s, &own, pos)) {
        const std::string key = specializationKey(name, own);     // one it leaves parameter-free made at first need, as the replay's read
        const Type *real = p_.dependentArgs(own) ? shallowId(templates_.at(name), key, own) : p_.lookup_.findTypedef(key);
        if (real == nullptr && patternMaker_ != nullptr) {
            real = patternMaker_->makeId(name, own, patternMaker_->patternAt_, nullptr);
            patternMaker_->classCensus_["made at first need: a member template's pattern"]++;
        }
        if (real != nullptr) r.type = real, r.at = nullptr;
        else r.why = "a class template-id over the parameters the program has not made";
        return r;
    }
    if (raw || !id || !argsUnder(s, o, name, &args, maker, pos)) {
        r.why = "a class template-id with an argument the binding does not carry";
        return r;
    }
    if (maker != nullptr && overReadLocal(args)) {     // [temp.dep.type]: the read's own class is no class the program has
        r.why = "a class template-id over the template's own local class";
        return r;
    }
    const Type *real = p_.lookup_.findTypedef(specializationKey(name, args));
    if (real == nullptr && maker != nullptr && templates_.count(name) != 0) {
        const bool was = maker->recordWritten_;     // the class made reads its own ids as any read does
        maker->recordWritten_ = false, real = maker->makeId(name, args, pos, nullptr), maker->recordWritten_ = was;
        maker->classCensus_["made at first need: a class template-id at a door"]++;
    }
    if (real == nullptr) r.why = "a class template-id over the parameters the program has not made";
    else { r.type = real; r.at = nullptr; }
    if (real != nullptr && maker != nullptr && needing_ != nullptr && needing_->s == &s) needing_->made.push_back(std::make_pair(o, real));
    return r;
}

// A member template's pattern's id arguments under `s` (3R-h): one of its own parameters renumbered as `s` maps it (`N`, `Ts...`),
// a type by Pattern, the rest by argUnder; false where one is not carried.
bool Templates::patternArgs(const Substituted &s, std::vector<TemplateArg> *args, std::size_t pos) const {
    for (TemplateArg &a : *args) {
        const int i = a.isTemplate ? -1 : a.isPack ? a.expandsParam : !a.isType && a.isParam ? a.paramIndex : -1;
        const Type *mine = nullptr;
        for (std::size_t k = 0; i >= 0 && k < s.from.size(); k++)
            if (s.from[k] == p_.types_.templateParam(i) && s.to[k] != nullptr && s.to[k]->kind() == Kind::TemplateParam) mine = s.to[k];
        if (mine != nullptr && a.isPack) a.expandsParam = static_cast<int>(mine->length()), a.pack.assign(1, mine);
        else if (mine != nullptr) a.paramIndex = static_cast<int>(mine->length());
        else if (a.isType && !a.isPack && !a.isTemplate && a.type != nullptr) {
            const Substitution r = substituteIn(s, a.type, Pattern, nullptr, pos);
            if (!r.carried()) return false;
            a.type = r.type;
        } else if (!argUnder(s, &a, false, nullptr, pos)) {
            const DepExpr *e = a.isType || a.isPack || !a.dependentValue ? nullptr : exprPattern(s, a.expr, pos);
            if (e == nullptr) return false;
            a.expr = e;
        }
    }
    return true;
}

// A value argument over both layers (`V<N + K>`, `V<N + sizeof(T)>`) as the replay's read keeps it: the class's value parameter
// the literal of its declared type it is bound to, one of the template's own renumbered, a type by Pattern; null where one is not.
const DepExpr *Templates::exprPattern(const Substituted &s, const DepExpr *e, std::size_t pos) const {
    if (e == nullptr) return nullptr;
    DepExpr n = *e;
    if (e->op == DepExpr::TemplateParam) {
        const Type *mine = nullptr;
        for (std::size_t k = 0; e->index >= 0 && k < s.from.size(); k++)
            if (s.from[k] == p_.types_.templateParam(e->index) && s.to[k] != nullptr && s.to[k]->kind() == Kind::TemplateParam) mine = s.to[k];
        const std::size_t i = static_cast<std::size_t>(e->index);
        if (mine != nullptr) n.index = static_cast<int>(mine->length());
        else if (e->index >= 0 && i < s.values.size() && i < s.valueTypes.size() && s.valueTypes[i] != nullptr && s.valueTypes[i]->isInteger())
            n.op = DepExpr::Literal, n.type = s.valueTypes[i], n.value = s.values[i], n.index = -1;
        else return nullptr;
        return p_.types_.intern(n);
    }
    if (e->op == DepExpr::QualifiedParamName) {     // R5: `Same<U, T>::value` in a member default's id, its class by Pattern
        const Substitution r = substituteIn(s, e->type, Pattern, nullptr, pos);
        if (!r.carried() || r.type == nullptr) return nullptr;
        n.type = r.type;
        return p_.types_.intern(n);
    }
    if (e->op != DepExpr::Literal && e->op != DepExpr::Operator && e->op != DepExpr::SizeofType) return nullptr;
    if (e->op == DepExpr::SizeofType) {     // one over no parameter left is the size it has, as the replay's read spells it
        const Substitution r = substituteIn(s, e->type, Pattern, nullptr, pos);
        if (!r.carried() || (!p_.dependentType(r.type) && !r.type->isComplete())) return nullptr;
        n.type = r.type;
        if (!p_.dependentType(r.type)) n.op = DepExpr::Literal, n.type = p_.types_.get(p_.target_.sizeType()), n.value = r.type->size(p_.target_);
    }
    for (const DepExpr *&k : n.kids)
        if ((k = exprPattern(s, k, pos)) == nullptr) return nullptr;
    return p_.types_.intern(n);
}

// Reading a pattern, not building a class: `Holder<T>` cannot be laid out, and the mangler and deduction read only its name and
// arguments. Registered so that `Box<T>::get` reads (the declarator's path looks the class up by name); its `$` collides with nothing.
const Type *Templates::shallowId(const TemplateDecl &decl, const std::string &tag, const std::vector<TemplateArg> &args) const {
    Type *shallow = p_.types_.structType(Kind::Struct, tag);
    if (!shallow->isSpecialization()) {
        shallow->setSpecialization(decl.name, args);
        shallow->setTemplateNamespace(decl.ns);
        if (classDoor_) readShallow_.push_back(shallow);
    }
    p_.lookup_.declareTypeName(tag, shallow);
    return shallow;
}

// The tag `name<args>` names: the class the program declared, or one made now through makeClass under the nesting bound, as the
// replay makes it reading the id; `*made` says which. Packs laid as the parser binds a template-id's (no type in the binding).
const Type *Templates::makeId(const std::string &name, const std::vector<TemplateArg> &args, std::size_t pos, bool *made) {
    const std::string tag = specializationKey(name, args);
    if (made != nullptr) *made = false;
    if (const Type *had = p_.lookup_.findTypedef(tag)) return had;
    std::vector<const Type *> types;
    std::vector<long long> vals;     // a value argument's, as argValued gave it
    const TemplateDecl &decl = templates_.at(name);
    Packs packed(decl.params.size());
    for (std::size_t k = 0; k < args.size(); k++) {
        types.push_back(args[k].isPack ? nullptr : args[k].type);
        vals.push_back(args[k].isType || args[k].isPack ? 0 : args[k].value);
        if (args[k].isPack && k < packed.size()) packed[k] = PackMembers(args[k].pack), packed[k].values = args[k].packValues;
    }
    if (p_.patternUses_) return heldForRead(decl, tag, types, vals, args, packed, pos);     // in a read, held as the replay's door holds it
    const Parser::Nesting deep(&p_, pos, "template instantiation");
    if (made != nullptr) *made = true;
    return makeClass(decl, tag, types, vals, args, packed, pos);
}

// A parameter list under `s`: a read's `Args... a` (or `const Args &...`) is one parameter per member of the pack `s` binds, made
// as Parser::packParameter makes them for the replay; kept as written where `s` binds no packs. The kernel's pack step: its first failure.
Templates::Substitutions Templates::substitute(const Substituted &s, const std::vector<const Type *> &params) const {
    return substituteList(s, params, nullptr, static_cast<std::size_t>(-1));
}

Templates::Substitutions Templates::substitute(const Substituted &s, const std::vector<const Type *> &params, At at) {
    return substituteList(s, params, this, at.pos);
}

// The list form's one loop, each parameter at Mapped or (with `maker`) at Made.
Templates::Substitutions Templates::substituteList(const Substituted &s, const std::vector<const Type *> &params, Templates *maker,
                                                   std::size_t pos, Ids below) const {
    const Ids ids = maker != nullptr ? Made : below == Pattern ? Pattern : Mapped;
    Substitutions list;
    list.why = nullptr, list.at = nullptr;
    std::vector<const Type *> &out = list.types;
    Substitution r = { nullptr, nullptr, nullptr };
    for (const Type *t : params) {
        const Type *q = t->kind() == Kind::PackExpansion ? t->pointee() : nullptr;
        while (q != nullptr && (q->unqualified() != q || q->isPointer() || q->isReference()))
            q = q->unqualified() != q ? q->unqualified() : q->isReference() ? q->referent() : q->pointee();
        if (q == nullptr || q->kind() != Kind::TemplateParam || static_cast<std::size_t>(q->length()) >= s.packs.size()) {
            r = substituteIn(s, t, ids, maker, pos);
            out.push_back(r.type);
            if (list.why == nullptr) list.why = r.why, list.at = r.at;
            continue;
        }
        const PackMembers &members = s.packs[static_cast<std::size_t>(q->length())];
        for (std::size_t k = 0; k < members.size(); k++) {
            Substituted one = s;
            one.from.insert(one.from.begin(), q), one.to.insert(one.to.begin(), members[k]);
            r = substituteIn(one, t->pointee(), ids, maker, pos);
            out.push_back(p_.types_.withoutConst(r.type));
            if (list.why == nullptr) list.why = r.why, list.at = r.at;
        }
    }
    return list;
}

// Slice 3g: the read laid `T a[N + 1]` with no bound; classShape folded it into `s.bounds`.
const Type *Templates::dataUnder(const Substituted &s, const Member &m) const {
    const std::map<std::string, long long>::const_iterator b = s.bounds.find(m.name);
    if (b == s.bounds.end() || !m.type->isArray() || m.type->length() != -1) return substitute(s, m.type).type;
    return p_.types_.arrayOf(substitute(s, m.type->pointee()).type, b->second);
}

// Slice 3g: a bound's tokens folded as int under the class's values - its non-type parameters, int literals, + - * / % and
// parentheses (`level` 0 additive, 1 multiplicative, 2 unary); false at any other token or past int.
static bool foldBound(const std::vector<Token> &k, std::size_t *t, std::size_t end, const std::vector<TemplateParam> &params,
                      const std::vector<long long> &values, int level, long long *out) {
    if (*t >= end) return false;
    if (level == 2) {
        const Token &x = k[*t];
        ++*t;
        if (x.is("-") || x.is("+")) { if (!foldBound(k, t, end, params, values, 2, out)) return false; *out = x.is("-") ? -*out : *out; return true; }
        if (x.is("(")) return foldBound(k, t, end, params, values, 0, out) && *t < end && k[(*t)++].is(")");
        if (x.kind == TokenKind::Num && !x.isFloat && !x.isChar && !x.suffixU && !x.suffixL && !x.suffixLL && x.value >= 0) { *out = x.value; return true; }
        for (std::size_t q = 0; q < params.size() && q < values.size(); q++)
            if (params[q].type != nullptr && params[q].type->isInteger() && !params[q].name.empty() && x.text == params[q].name)
                { *out = values[q]; return true; }
        return false;
    }
    if (!foldBound(k, t, end, params, values, level + 1, out)) return false;
    while (*t < end && (level == 0 ? k[*t].is("+") || k[*t].is("-") : k[*t].is("*") || k[*t].is("/") || k[*t].is("%"))) {
        const std::string op = k[(*t)++].text;
        long long b = 0;
        if (!foldBound(k, t, end, params, values, level + 1, &b) || ((op == "/" || op == "%") && b == 0)) return false;
        *out = op == "+" ? *out + b : op == "-" ? *out - b : op == "*" ? *out * b : op == "/" ? *out / b : *out % b;
        if (*out < INT_MIN || *out > INT_MAX) return false;
    }
    return true;
}

// Slice 3h: the read's DepExpr of an argument (`X<N + 1>`) folded under `values` as foldBound folds a bound's tokens. 4d: with
// `wide`, a `bool` literal, `!`, `&&` `||` and a size or a static member through `wide`'s leaf; 3R-d: a comparison by the
// evaluator's arithmetic (operands at or above 0 unless `wide`, where signedness cannot differ) and `?:`'s chosen arm.
static bool foldArg(const DepExpr *e, const std::vector<long long> &values, long long *out, const Templates::FoldLeaf *wide = nullptr) {
    long long a = 0, b = 0;
    if (e->op == DepExpr::Literal)
        return !e->floating && e->type != nullptr && (e->type->kind() == Kind::Int || (wide != nullptr && e->type->kind() == Kind::Bool)) &&
               (*out = e->value) >= 0;
    if (wide != nullptr && (e->op == DepExpr::SizeofType || e->op == DepExpr::QualifiedParamName)) return wide->leaf(e, out);
    if (e->op == DepExpr::TemplateParam)
        return e->index >= 0 && static_cast<std::size_t>(e->index) < values.size() && ((*out = values[static_cast<std::size_t>(e->index)]), true);
    if (e->op == DepExpr::Operator && e->code == "qu" && e->kids.size() == 3)
        return foldArg(e->kids[0], values, &a, wide) && foldArg(e->kids[a != 0 ? 1 : 2], values, out, wide);
    if (e->op != DepExpr::Operator || e->kids.empty() || e->kids.size() > 2 || !foldArg(e->kids[0], values, &a, wide)) return false;
    if (e->kids.size() == 1)
        return (e->code == "ng" || e->code == "ps" || (wide != nullptr && e->code == "nt")) && ((*out = e->code == "ng" ? -a : e->code == "nt" ? !a : a), true);
    if (!foldArg(e->kids[1], values, &b, wide) || ((e->code == "dv" || e->code == "rm") && (b <= 0 || a < 0))) return false;
    static const char *const tests[] = { "eq", "ne", "lt", "gt", "le", "ge" };
    static const Arith compare[] = { Arith::Eq, Arith::Ne, Arith::Lt, Arith::Gt, Arith::Le, Arith::Ge };
    for (std::size_t i = 0; i < sizeof tests / sizeof tests[0]; i++)
        if (e->code == tests[i]) return (wide != nullptr || (a >= 0 && b >= 0)) && integerArith(compare[i], a, b, false, out) == ArithFault::None;
    if (wide != nullptr && (e->code == "aa" || e->code == "oo")) return (*out = e->code == "aa" ? a && b : a || b), true;
    *out = e->code == "pl" ? a + b : e->code == "mi" ? a - b : e->code == "ml" ? a * b : e->code == "dv" ? a / b : a % b;
    return (e->code == "pl" || e->code == "mi" || e->code == "ml" || e->code == "dv" || e->code == "rm") && *out >= INT_MIN && *out <= INT_MAX;
}

// Slice 3f: a non-type argument under `s`: the class's parameter `$P<i>` at its value, or (3h) its expression folded; a written
// one (a read class's are its stand-ins), no. 4d: `wide` folds as foldArg's.
static bool argValued(const Templates::Substituted &s, TemplateArg *a, const Templates::FoldLeaf *wide = nullptr) {
    long long v = 0;
    if (!a->isType && !a->isPack && !a->isTemplate && a->expr != nullptr && a->dependentValue && foldArg(a->expr, s.values, &v, wide) && v >= 0)
        return a->expr = nullptr, a->dependentValue = false, a->value = v, true;
    if (a->isType || a->isPack || a->isTemplate || a->expr != nullptr || a->dependentValue || !a->isParam) return false;
    if (a->paramIndex < 0 || static_cast<std::size_t>(a->paramIndex) >= s.values.size()) return false;
    a->isParam = false, a->value = s.values[static_cast<std::size_t>(a->paramIndex)];
    return true;
}

// Slice 3t: a value written in a stand-in's list (`C<3>`), which idUnder laid as the bound template's argument.
static bool writtenValue(const TemplateArg &a) {
    return !a.isType && !a.isPack && !a.isTemplate && a.expr == nullptr && !a.isParam && !a.dependentValue;
}

// An id's arguments (idUnder's, of template `name`) under `s`: packs expanded, values folded, types substituted; false at one
// that stays a parameter. With `maker` (the id step at Made), an id among them made too and one not carried a failure; in a
// typedef's record there (3R-f, recordWritten_) a value written in the id is kept (`If<true, T, T *>`), as a stand-in's (3t).
bool Templates::argsUnder(const Substituted &s, const Type *o, const std::string &name, std::vector<TemplateArg> *args, Templates *maker,
                          std::size_t pos) const {
    std::string written;
    const bool bound = (readId(o, &written, nullptr) && written != name) || (maker != nullptr && maker->recordWritten_ && readPartials_.count(o) == 0);
    for (std::size_t k = 0; k < args->size(); k++)
        if (!argUnder(s, &(*args)[k], bound, maker, pos)) return false;
    return true;
}

// One argument's type under `s`: the map's (Mapped), or at Made as the recursion carries it - false there where it is not carried.
bool Templates::argTypeUnder(const Substituted &s, const Type **t, Templates *maker, std::size_t pos) const {
    if (maker != nullptr && (*t)->isSpecialization() && (*t)->isStructOrUnion() && readIds_.count(*t) == 0 && !p_.dependentType(*t) &&
        p_.lookup_.findTypedef((*t)->tag()) == *t && !overParameters((*t)->tag()))
        return true;     // `ratio<1, 1000>`, the program's class a pattern's id carries (chrono:52's ratio_divide<Period2, Period>)
    const Substitution r = substituteIn(s, *t, maker != nullptr ? Made : Mapped, maker, pos);
    *t = r.type;
    return maker == nullptr || r.carried();
}

// The kernel's argument step, one of an id's under `s` (`bound`: a stand-in's list, its written values kept): a value folded, a
// type substituted, a class template kept; a pack as the replay's template-id lists it - `Ts...` the members `s` binds to Ts, each
// other member substituted. False where one stays a parameter, `s` binds no such pack or a member does (`List<M>` of a non-type M).
bool Templates::argUnder(const Substituted &s, TemplateArg *a, bool bound, Templates *maker, std::size_t pos) const {
    if (!a->isPack || a->isTemplate) {
        if (!a->isType && (argValued(s, a, s.leaf) || (bound && writtenValue(*a)))) return true;
        if (a->isTemplate && a->type->isTemplateName()) return true;     // a class template, bound or written
        if (!a->isType || a->isPack || a->isTemplate || a->expr != nullptr || a->isParam) return false;
        return argTypeUnder(s, &a->type, maker, pos);
    }
    PackMembers out;
    for (std::size_t k = 0; k < a->pack.size(); k++) {
        const Type *m = a->pack[k];
        long long v = 0;     // 3R-d: a member the read kept as its expression, folded as argValued folds a non-pack one
        if (k < a->packExprs.size() && a->packExprs[k] != nullptr && !(foldArg(a->packExprs[k], s.values, &v) && v >= 0)) return false;
        if (k < a->packExprs.size() && a->packExprs[k] != nullptr) { out.push_back(m), out.values.push_back(v); continue; }
        const bool expansion = a->expandsParam >= 0 && m->kind() == Kind::TemplateParam && m->length() == a->expandsParam;
        const std::size_t q = static_cast<std::size_t>(a->expandsParam);
        if (expansion && (q >= s.packs.size() || s.packs[q].values.size() != (a->packIsValue ? s.packs[q].size() : 0))) return false;
        if (expansion) out.insert(out.end(), s.packs[q].begin(), s.packs[q].end());
        if (expansion) out.values.insert(out.values.end(), s.packs[q].values.begin(), s.packs[q].values.end());
        if (expansion) continue;
        if (a->packIsValue && (m->kind() == Kind::TemplateParam || k >= a->packValues.size())) return false;
        const Type *u = m;
        if (!argTypeUnder(s, &u, maker, pos)) return false;
        out.push_back(u);
        if (a->packIsValue) out.values.push_back(a->packValues[k]);
    }
    for (std::size_t k = 0; k < out.size(); k++) if (out[k] == nullptr || p_.dependentType(out[k])) return false;
    a->pack = out, a->packValues = out.values, a->expandsParam = -1, a->packExprs.clear();
    if (a->type != nullptr) a->type = substitute(s, a->type).type;
    return true;
}

const Type *Templates::valueUnder(const Substituted &s, const Type *t) const {
    const Type *u = substitute(s, t).type;
    return u != nullptr && u->isReference() ? u->referent() : u;      // [expr]/5
}

// A reference cast's referent and category as the read records them (Parser::staticCast), collapsed as written ([dcl.ref]/6).
std::pair<const Type *, bool> Templates::castUnder(const Substituted &s, const std::pair<const Type *, bool> &read) const {
    const Type *w = substitute(s, read.second ? p_.types_.rvalueReferenceTo(read.first) : p_.types_.referenceTo(read.first)).type;
    return std::make_pair(w->referent(), w->isRValueReference());
}

// A node's cast as the typed tree records it (Typer::record) and holds it (recordDiffers): the parser's, under `binding` -
// Keyed, so a shallow id is the class need() made (valueCast, boundDelete), not the read's cleared one.
std::pair<TypeId, bool> Templates::castRecord(std::uint32_t id, const std::string &binding) const {
    const std::unordered_map<std::uint32_t, std::pair<const Type *, bool> >::const_iterator ref = p_.refCastTypes_.find(id);
    const std::unordered_map<std::uint32_t, const Type *>::const_iterator cast = p_.castTypes_.find(id);
    std::pair<const Type *, bool> c(ref != p_.refCastTypes_.end() ? ref->second.first : cast != p_.castTypes_.end() ? cast->second : nullptr,
                                    ref != p_.refCastTypes_.end() && ref->second.second);
    if (!binding.empty() && c.first != nullptr)
        c = ref != p_.refCastTypes_.end() ? castUnder(bound_.at(binding).s, c) : std::make_pair(substitute(bound_.at(binding).s, c.first, Keyed).type, false);
    return std::make_pair(TypeTable::id(c.first), c.second);
}

// R5-b: a read's `T()` - a value cast with no operand - to an arithmetic type or an object pointer, `to` its type under the
// binding: that type unqualified, whose zero it is ([dcl.init]/8, functionalCast's keywordValues_); else null.
const Type *Templates::valueInitScalar(syntax::NodeId id, const Type *to) const {
    const syntax::Tree &st = p_.syntaxTree_;
    if (st.node(id).kind != syntax::Kind::Cast || st.node(id).count != 0 || p_.refCastTypes_.count(id.v) != 0 || p_.castTypes_.count(id.v) == 0)
        return nullptr;
    if (to == nullptr || p_.dependentType(to) || to->isReference() || !(to->isArithmetic() || to->isPointer())) return nullptr;
    return to->unqualified();
}

// R5-b: a read's `T()` of a class under the binding ([dcl.init]/8): built by the default constructor constructorFor chooses -
// zeroed first where it is implicit (Typer::temporaryBuilt) - or, a class no constructor builds, zeroed; false where T is no class.
bool Templates::valueInitClass(syntax::NodeId id, const Substituted &s, std::size_t *chosen, std::string *why) {
    const Type *to = need(s, p_.castTypes_.at(id.v)).type;
    if (to == nullptr || p_.dependentType(to) || to->isReference() || !to->isStructOrUnion()) return false;
    const Type *cls = to->unqualified();
    const Signature *f = nullptr;
    *chosen = static_cast<std::size_t>(-1);
    if (!cls->isComplete() || cls->kind() == Kind::Union || cls->polymorphic() || cls->hasVirtualBase())
        *why = "a value-initialised class `T()` of a union, a polymorphic class or one with a virtual base";
    else if (!p_.constructedClass(cls) && p_.needsConstruction(cls) && p_.lookup_.overloadsOf(Parser::constructorKey(cls->tag())) == nullptr)
        *why = "a value-initialised class `T()` whose members' classes have constructors";
    else if ((p_.needsConstruction(cls) || p_.hasConstructors(cls->tag())) &&
             (*why = constructorFor(cls, std::vector<const Type *>(), "a value-initialised class `T()`", &f, Ranking().withDefaults())).empty() && f == nullptr)
        *why = "a value-initialised class `T()` no default constructor builds";
    else if (why->empty() && f != nullptr && !f->params.empty() && (f->fromTemplate || cls->isSpecialization() || defaultsOf(static_cast<std::size_t>(f - &p_.lookup_.functions_[0]), cls) == nullptr))
        *why = "a value-initialised class `T()` by a constructor with defaults of a template, or none the read holds";
    if (why->empty() && f != nullptr) *chosen = static_cast<std::size_t>(f - &p_.lookup_.functions_[0]);
    return true;
}

// A dependent decltype's operand the read holds as an expression and notes no syntax for, so its parts are not the replay's.
static bool unnotedOperand(const DepExpr *e) {
    if (e == nullptr) return false;
    if (e->op == DepExpr::SizeofType || e->op == DepExpr::SizeofExpr || e->op == DepExpr::Cast || e->op == DepExpr::CastList ||
        e->op == DepExpr::StaticCast || e->op == DepExpr::QualifiedParamName || e->op == DepExpr::TemplateParam)
        return true;
    for (std::size_t k = 0; k < e->kids.size(); k++) if (unnotedOperand(e->kids[k])) return true;
    return false;
}

static bool scalarArray(const Type *t) { return t->isArray() && t->pointee()->unqualified()->isScalar(); }

// Slice 1 covers a free function template over type parameters whose read body makes no call, member access or object:
// nothing in it waits on [temp.dep.candidate]'s lookup (M8rev M7). Its build is owed; a covered body replays and is counted.
bool Templates::instantiate(std::size_t i, const Binding &b, std::string *why) {
    const Specialization sp = specializations_[i];     // a copy: a request below may grow specializations_
    if (sp.explicitly) return *why = "replayed: an explicit specialization", false;
    if (replayed_.count(sp.symbol) != 0) return *why = "replayed: its made body is outside the lowering", false;
    const std::size_t at = readAt(sp);
    if (at != sp.start) {     // a type pack: its length's read, made at need
        const std::map<std::string, std::vector<TemplateDecl> >::const_iterator t = fnTemplates_.find(sp.name);
        const TemplateDecl *decl = nullptr;
        for (std::size_t k = 0; t != fnTemplates_.end() && k < t->second.size(); k++)
            if (t->second[k].afterParams == sp.start) decl = &t->second[k];
        if (decl == nullptr || readArity(*decl, sp.packs) != at) return *why = "replayed: a pack or template parameter, bound by name", false;
    }
    std::map<int, std::string> boundTemplates;     // a template template parameter bound to a class template, as classShape's (3s)
    for (std::size_t q = 0; q < sp.params.size(); q++) {
        if (sp.params[q].isPack && at != sp.start) continue;
        std::map<std::string, TemplateDecl>::const_iterator tt = sp.params[q].isTemplate && !sp.params[q].isPack && q < sp.binding.size() && sp.binding[q] != nullptr &&
            sp.binding[q]->isTemplateName() ? p_.findTemplate(sp.binding[q]->templateName()) : templates_.end();
        if (tt != templates_.end() && tt->second.isClass && !tt->second.isAlias && tt->second.ttParam < 0 && tt->first == tt->second.name) {
            boundTemplates[static_cast<int>(q)] = tt->first;
            continue;
        }
        if (sp.params[q].isPack || sp.params[q].isTemplate) return *why = "replayed: a pack or template parameter, bound by name", false;
        const Type *pt = sp.params[q].type != nullptr ? Parser::paramTypeIn(sp.params[q], sp.binding) : nullptr;
        if (pt != nullptr && (pt->unqualified() != p_.types_.get(Kind::Int) || q >= b.values.size()))
            return *why = "replayed: a non-type parameter of a type other than int, bound by name", false;
    }
    for (std::size_t q = 0; q < b.types.size(); q++) {
        if (q < sp.params.size() && sp.params[q].type != nullptr) continue;     // a non-type parameter: its value, in valueShape
        if (q < sp.params.size() && sp.params[q].isPack) continue;     // its members, below
        if (boundTemplates.count(static_cast<int>(q)) != 0) continue;
        if (!b.types[q].valid()) return *why = "replayed: a type parameter bound to no type", false;
        // A class's locals are built by records keyed on the replay's own nodes (Typer::localBuilt): a class is bound where no
        // object of it is built, copied or destroyed - reached by reference or pointer alone (boundObject, in substShape).
        const Type &bt = *p_.types_.type(b.types[q])->unqualified();
        const Type *to = bt.isReference() && !bt.isRValueReference() ? bt.referent()->unqualified() : nullptr;   // `T &&` from an lvalue
        const std::string plain = bt.isScalar() || (to != nullptr && to->isScalar()) || scalarArray(to != nullptr ? to : &bt) ? std::string() : boundClass(to != nullptr && to->kind() == Kind::Struct ? *to : bt);
        if (!plain.empty()) return *why = "replayed: a type parameter bound to " + plain, false;
    }
    for (std::size_t q = 0; at != sp.start && q < sp.params.size(); q++)
        for (std::size_t m = 0; sp.params[q].isPack && m < sp.packs[q].size(); m++) {
            const Type &bt = *sp.packs[q][m]->unqualified();
            const Type *to = bt.isReference() && !bt.isRValueReference() ? bt.referent()->unqualified() : nullptr;
            const std::string plain = bt.isScalar() || (to != nullptr && to->isScalar()) || scalarArray(to != nullptr ? to : &bt) ? std::string() : boundClass(to != nullptr && to->kind() == Kind::Struct ? *to : bt);
            if (!plain.empty()) return *why = "replayed: a pack member bound to " + plain, false;
        }
    const std::map<std::size_t, syntax::NodeId>::const_iterator read = readBody_.find(at);
    if (read == readBody_.end()) return *why = "replayed: no body read at the declaration", false;
    const std::map<std::size_t, std::size_t>::const_iterator fn = readFnAt_.find(at);
    bool classByValue = false;     // R5-f (m8r5f4): returnsCopied asks each `return` once the binding is made
    for (std::size_t q = 0; q < b.types.size() && fn != readFnAt_.end(); q++)
        classByValue = classByValue || (readFns_[fn->second].returns() != nullptr && b.types[q].valid() &&
                                         p_.types_.type(b.types[q])->unqualified()->isStructOrUnion() &&
                                         readFns_[fn->second].returns()->unqualified() == p_.types_.templateParam(static_cast<int>(q)));
    // Slice 2b: the replay still lays the frame; the Typer types this read under `b` and the lowering takes it (Typer::typeBody).
    Bound made;
    made.read = read->second;
    for (std::size_t q = 0; q < b.types.size(); q++) {
        if (q < sp.params.size() && sp.params[q].type != nullptr) continue;
        if (q < sp.params.size() && sp.params[q].isPack) {
            for (std::size_t m = 0; at != sp.start && m < sp.packs[q].size(); m++)
                made.s.from.push_back(p_.types_.packMember(static_cast<int>(q), m)), made.s.to.push_back(sp.packs[q][m]);
            continue;
        }
        if (boundTemplates.count(static_cast<int>(q)) != 0) continue;
        made.s.from.push_back(p_.types_.templateParam(static_cast<int>(q)));
        made.s.to.push_back(p_.types_.type(b.types[q]));
    }
    made.s.templates = boundTemplates;
    std::vector<syntax::NodeId> requests;
    Needing needing = { &made.s, std::vector<std::pair<const Type *, const Type *> >() };
    Needing *const outerNeeding = needing_;
    needing_ = &needing;
    const std::unordered_map<std::uint32_t, const Type *>::const_iterator written = p_.declaredReturns_.find(read->second.v);
    readReturns_ = written != p_.declaredReturns_.end() && written->second != nullptr ? written->second     // `const T &min(...)`: as written, not its emitted pointer
                 : fn != readFnAt_.end() ? readFns_[fn->second].returns() : nullptr;
    bodyReturns_ = readReturns_ != nullptr ? substitute(made.s, readReturns_).type : nullptr;
    if (bodyReturns_ != nullptr && p_.dependentType(bodyReturns_)) bodyReturns_ = need(made.s, readReturns_).type;     // `basic_string<C>`
    bodyThis_ = -1;
    struct CopiesBack { Copies *&at, *was; ~CopiesBack() { at = was; } } copiesBack = { copiesHeld_, copiesHeld_ };
    copiesHeld_ = &made.copies;
    int depth = 0;
    bool trailing = false;
    std::size_t bodyAt = sp.start;     // the body's `{`, where the replay's nrvoNamed reads from
    for (; bodyAt < p_.tokens_.size() && !(depth == 0 && (p_.tokens_[bodyAt].is("{") || p_.tokens_[bodyAt].is(";"))); bodyAt++) {
        depth += p_.tokens_[bodyAt].is("(") ? 1 : p_.tokens_[bodyAt].is(")") ? -1 : 0;
        trailing = trailing || (depth == 0 && p_.tokens_[bodyAt].is("->"));
    }
    std::vector<std::uint32_t> returnedOperators;
    const std::string copies = classByValue ? returnsCopied(read->second, made.s, &returnedOperators) : std::string();
    if (!copies.empty()) return needing_ = outerNeeding, *why = "replayed: " + copies, false;
    bodyOpen_ = bodyAt;
    std::vector<std::uint32_t> casts, *const outerCasts = castsHeld_;
    castsHeld_ = &casts;
    std::vector<Passed> passes, *const outerPassed = passedHeld_;
    passedHeld_ = &passes;
    std::map<std::uint32_t, std::pair<std::string, const Type *> > *const outerReturns = returnsHeld_;
    const std::vector<FrameEvent> *const outerFrames = returnFrames_;
    const std::map<std::size_t, std::vector<FrameEvent> >::const_iterator frames = readFrames_.find(at);
    returnsHeld_ = &made.returns, returnFrames_ = frames != readFrames_.end() ? &frames->second : nullptr;
    std::map<std::uint32_t, std::pair<std::size_t, const Type *> > *const outerConverts = convertsHeld_, *const outerReturned = returnsConverted_;
    convertsHeld_ = returnsConverted_ = &made.converts;
    std::map<std::uint32_t, std::pair<std::size_t, const Type *> > *const outerArrows = arrowsHeld_;
    std::map<std::uint32_t, std::pair<long long, const Type *> > *const outerEnumerators = enumeratorsHeld_;
    std::map<std::uint32_t, const Type *> *const outerPlains = plainsHeld_;
    arrowsHeld_ = &made.arrows, enumeratorsHeld_ = &made.enumerators, plainsHeld_ = &made.plains;
    std::vector<std::pair<std::string, std::size_t> > shaped, *const usesOuter = p_.usesSeen_;
    p_.usesSeen_ = &shaped;
    const std::string shape = substShape(read->second, made.s, &made.calls, &made.members, &made.assigns, &requests, &made.deletes, &made.addresses);
    p_.usesSeen_ = usesOuter;
    if (usesOuter != nullptr) usesOuter->insert(usesOuter->end(), shaped.begin(), shaped.end());
    for (const std::pair<std::string, std::size_t> &u : shaped) made.shapeUses.push_back(u.second);
    castsHeld_ = outerCasts, passedHeld_ = outerPassed, returnsHeld_ = outerReturns, returnFrames_ = outerFrames, bodyOpen_ = static_cast<std::size_t>(-1);
    convertsHeld_ = outerConverts, returnsConverted_ = outerReturned, arrowsHeld_ = outerArrows, enumeratorsHeld_ = outerEnumerators, plainsHeld_ = outerPlains;
    needing_ = outerNeeding;
    if (!shape.empty()) return *why = "replayed: " + shape, false;
    const std::string inPlace = inPlaceReturns(read->second, made.s, &made);     // m8r5e74: make_pair's `return pair<T1, T2>(a, b);`
    if (!inPlace.empty()) return *why = "replayed: " + inPlace, false;
    const std::string ranged = rangesMade(read->second, made.s, &made);
    if (!ranged.empty()) return *why = "replayed: " + ranged, false;
    const std::string value = valueShape(read->second, sp, &made.values);
    if (!value.empty()) return *why = "replayed: " + value, false;
    // A trailing decltype's operand the read keeps no syntax for leaves the function other parts than the replay's.
    const std::unordered_map<std::uint32_t, const Type *>::const_iterator ret = p_.declaredReturns_.find(read->second.v);
    if (trailing && ret != p_.declaredReturns_.end() && ret->second != nullptr && unnotedOperand(ret->second->unqualified()->dependentExpr()))
        return *why = "replayed: a trailing 'decltype' over a sizeof, cast or qualified name, which the read notes in other parts", false;
    const Specialization outer = sp;     // `sp` may move
    plainsHeld_ = &made.plains;     // a requested call's arguments: a plain class's temporary among them
    const std::string asked = requestAll(outer, &requests, made.s, &made.calls, &needing);
    plainsHeld_ = outerPlains;
    if (!asked.empty()) return *why = "replayed: " + asked, false;
    returnsConverted_ = &made.converts;     // a held `new T(args)`'s converted arguments (boundClassNew)
    const std::string placed = placedAfter(made.s, made.calls, &made.deletes);
    returnsConverted_ = outerReturned;
    if (!placed.empty()) return *why = "replayed: " + placed, false;
    needing_ = &needing, returnsConverted_ = &made.converts, enumeratorsHeld_ = &made.enumerators;     // a held temporary's arguments need their classes as the walk's did
    plainsHeld_ = &made.plains;
    const std::string cast = castsAfter(made.s, &made.calls, &made.members, casts);
    needing_ = outerNeeding, returnsConverted_ = outerReturned, enumeratorsHeld_ = outerEnumerators, plainsHeld_ = outerPlains;
    if (!cast.empty()) return *why = "replayed: " + cast, false;
    const std::string results = resultsTaken(read->second, requests, made, made.s);
    if (!results.empty()) return *why = "replayed: " + results, false;
    const std::string pass = passedAfter(made.calls, passes);
    if (!pass.empty()) return *why = "replayed: " + pass, false;
    const std::string through = pointerCallsBind(read->second, made.s, made.calls);
    if (!through.empty()) return *why = "replayed: " + through, false;
    for (std::uint32_t o : returnedOperators) {
        const std::map<std::uint32_t, std::size_t>::const_iterator c = made.calls.find(o);
        if (c == made.calls.end() || made.members.count(o) != 0 || p_.lookup_.functions_[c->second].returns->unqualified() != bodyReturns_->unqualified())
            return *why = "replayed: a returned operator other than a function's returning the function's class, which its copy would build", false;
    }
    for (const syntax::NodeId r : requests) {     // a deduced operator's class result is the returned value alone: no other user binds it
        const std::map<std::uint32_t, std::size_t>::const_iterator c = made.calls.find(r.v);
        if (p_.syntaxTree_.node(r).kind == syntax::Kind::Binary && c != made.calls.end() && p_.lookup_.functions_[c->second].returns->isStructOrUnion() &&
            std::find(returnedOperators.begin(), returnedOperators.end(), r.v) == returnedOperators.end())
            return *why = "replayed: a deduced operator's class result other than the function's returned value, which its user binds", false;
    }
    made.s.needed = needing.made;     // what the door made the body is typed and checked by, as the map answers it
    bound_[outer.symbol] = made;
    return *why = "covered: typed under the binding, the replay's frame kept", false;
}

// A deduced call's class result goes where the class is taken: a member named on it, an argument, a cast, a statement, a local
// or a return of a class, an operator or an assignment chosen over it. Elsewhere a scalar is wanted, by a conversion no record holds.
std::string Templates::resultsTaken(syntax::NodeId body, const std::vector<syntax::NodeId> &requests, const Bound &made, const Substituted &s) {
    const syntax::Tree &st = p_.syntaxTree_;
    std::set<std::uint32_t> results;
    for (const syntax::NodeId r : requests) {
        const std::map<std::uint32_t, std::size_t>::const_iterator c = made.calls.find(r.v);
        if (st.node(r).kind == syntax::Kind::Call && c != made.calls.end() && p_.lookup_.functions_[c->second].returns->isStructOrUnion()) results.insert(r.v);
    }
    std::vector<syntax::NodeId> walk(results.empty() ? 0 : 1, body);
    while (!walk.empty()) {
        const syntax::NodeId n = walk.back();
        walk.pop_back();
        const syntax::Kind k = st.node(n).kind;
        for (std::uint32_t i = 0; i < st.node(n).count; i++) {
            syntax::NodeId c = st.child(n, i);
            walk.push_back(c);
            while (st.node(c).kind == syntax::Kind::Paren && st.node(c).count == 1) c = st.child(c, 0);
            if (k == syntax::Kind::Paren || results.count(c.v) == 0) continue;
            const std::unordered_map<std::uint32_t, const Type *>::const_iterator v = k == syntax::Kind::Var ? p_.declaredTypes_.find(n.v) : p_.declaredTypes_.end();
            const Type *wanted = v != p_.declaredTypes_.end() && v->second != nullptr ? substitute(s, v->second).type : k == syntax::Kind::Return ? bodyReturns_ : nullptr;
            if (wanted != nullptr && wanted->isReference()) wanted = wanted->referent();
            const bool scalar = wanted != nullptr && !p_.dependentType(wanted) && wanted->isScalar();
            const bool chosen = made.calls.count(n.v) != 0 || (k == syntax::Kind::Assign && made.assigns.count(st.child(n, i).v) != 0);
            const bool taken = k == syntax::Kind::Member || (k == syntax::Kind::Call && i != 0) || k == syntax::Kind::Cast || k == syntax::Kind::ExprStmt ||
                               ((k == syntax::Kind::Var || k == syntax::Kind::Return) && !scalar) || chosen;
            if (!taken) return "a deduced call's class result where a scalar is wanted, which the replay converts";
        }
    }
    return std::string();
}

// The requests in the replay's order: a call's node is noted as its door fires, after its arguments, so the read's node
// order is the doors' - an argument that is a call is asked, and recorded, before the call it is passed to.
std::string Templates::requestAll(const Specialization outer, std::vector<syntax::NodeId> *requests, const Substituted &s,
                                  std::map<std::uint32_t, std::size_t> *calls, Needing *needing,
                                  std::map<std::uint32_t, const Type *> *members) {
    std::vector<std::uint32_t> order;
    for (std::size_t q = 0; q < requests->size(); q++) order.push_back((*requests)[q].v);
    std::sort(order.begin(), order.end());
    Needing *const outerNeeding = needing_;
    for (std::size_t q = 0; q < order.size(); q++) {
        const syntax::NodeId call(order[q]);
        std::size_t chosen = 0;
        if (needing != nullptr) needing_ = needing;
        const std::vector<TemplateDecl> *own = members != nullptr ? ownMemberTemplates(call) : nullptr;
        const Type *full = nullptr;
        const std::string asked = own != nullptr ? ownMemberTemplateCall(*own, call, s, *calls, &chosen, &full)
                                                 : requestCall(outer, call, s, *calls, &chosen);
        needing_ = outerNeeding;
        if (!asked.empty()) return asked;
        (*calls)[call.v] = chosen;
        if (full != nullptr) (*members)[call.v] = (*members)[p_.syntaxTree_.child(call, 0).v] = full;
        if (p_.syntaxTree_.node(call).kind != syntax::Kind::Binary) (*calls)[p_.syntaxTree_.child(call, 0).v] = chosen;     // an operand is no callee
    }
    // A replay beside the body runs after these, so each operator is asked again over the specializations the others made, its choice the same.
    std::vector<syntax::NodeId> operators;
    for (std::size_t q = 0; q < order.size(); q++)
        if (p_.syntaxTree_.node(syntax::NodeId(order[q])).kind == syntax::Kind::Binary && (members == nullptr || ownMemberTemplates(syntax::NodeId(order[q])) == nullptr))
            operators.push_back(syntax::NodeId(order[q]));
    for (std::size_t q = 0; operators.size() > 1 && q < operators.size(); q++) {
        std::size_t again = 0;
        if (needing != nullptr) needing_ = needing;
        const std::string asked = requestCall(outer, operators[q], s, *calls, &again);
        needing_ = outerNeeding;
        if (!asked.empty()) return asked;
        if (again != (*calls)[operators[q].v]) return "a deduced operator another one's specialization answers once made, which the replay ranks after it";
    }
    return std::string();
}

// Slice 2f (M8rev L2): a value-dependent name in the read is worth what the replay folds it to - a non-type parameter of type
// int its argument, a const int local made from one its initialiser under them; any other mark replays by name.
std::string Templates::valueShape(syntax::NodeId body, const Specialization &sp, std::map<std::uint32_t, std::size_t> *values) const {
    const syntax::Tree &st = p_.syntaxTree_;
    std::map<std::string, int> params;
    for (std::size_t q = 0; q < sp.params.size() && q < sp.values.size(); q++)
        if (sp.params[q].type != nullptr) params[sp.params[q].name] = static_cast<int>(sp.values[q]);
    if (params.empty()) return std::string();
    std::map<std::string, int> consts;        // a const local's initialiser, by its node
    std::map<std::string, int> declared;
    std::vector<syntax::NodeId> marked;
    for (std::vector<syntax::NodeId> work(1, body); !work.empty(); ) {
        const syntax::NodeId id = work.back();
        work.pop_back();
        const syntax::Node n = st.node(id);
        for (std::uint32_t c = 0; c < n.count; c++) work.push_back(st.child(id, c));
        if ((n.marks & syntax::ValueDependent) != 0 || n.kind == syntax::Kind::Name) marked.push_back(id);
        const std::unordered_map<std::uint32_t, Local>::const_iterator l =
            n.kind == syntax::Kind::Var ? p_.declaredLocals_.find(id.v) : p_.declaredLocals_.end();
        if (l == p_.declaredLocals_.end()) continue;
        const Type *t = l->second.type;
        if (t != nullptr && t->unqualified()->isArray()) return "an array local beside a non-type parameter, its bound the read's stand-in";
        if (!l->second.staticName.empty() && st.holds(id, syntax::ValueDependent))
            return "a static local over a non-type parameter, its value the read's stand-in";
        declared[l->second.name]++;
        if (l->second.valueDependent && n.count == 1 && t != nullptr && t->unqualified() == p_.types_.get(Kind::Int))
            consts[l->second.name] = static_cast<int>(st.child(id, 0).v);
    }
    for (std::size_t k = 0; k < marked.size(); k++) {
        const std::string name = st.text(marked[k]);
        long long v = 0;
        // A read of a const local made from a parameter the read left unmarked is the replay's constant as well.
        if ((st.node(marked[k]).marks & syntax::ValueDependent) == 0 && (st.node(marked[k]).kind != syntax::Kind::Name || consts.count(name) == 0)) continue;
        if (st.node(marked[k]).kind != syntax::Kind::Name || declared[name] > 1 || (declared[name] != 0 && params.count(name) != 0) ||
            !foldUnder(marked[k], params, consts, 0, &v))
            return "a value-dependent name the binding does not fold, bound by name";
        if (p_.resolutions_.at(marked[k].v).what == Parser::Resolved::Local) continue;     // read as the replay reads it, from its slot
        (*values)[marked[k].v] = static_cast<std::size_t>(v + 2147483648LL);     // in int, so 0 to 2^32 - 1
    }
    return std::string();
}

// cx-m86s: with no non-type parameter, a value-dependent name is the class's own enumerator (`isInt = same<T, int>::value`),
// worth the made class `key`'s enumerator of that name; any other mark replays by name.
std::string Templates::enumeratorsUnder(syntax::NodeId body, const std::string &key, std::map<std::uint32_t, std::size_t> *values) const {
    const syntax::Tree &st = p_.syntaxTree_;
    for (std::vector<syntax::NodeId> work(1, body); !work.empty(); ) {
        const syntax::NodeId id = work.back();
        work.pop_back();
        const syntax::Node n = st.node(id);
        for (std::uint32_t c = 0; c < n.count; c++) work.push_back(st.child(id, c));
        if ((n.marks & syntax::ValueDependent) == 0) continue;
        const std::unordered_map<std::uint32_t, Parser::Resolved>::const_iterator r = p_.resolutions_.find(id.v);
        if (n.kind != syntax::Kind::Name || r == p_.resolutions_.end() || r->second.what != Parser::Resolved::Enumerator)
            return "a value-dependent name the binding does not fold, bound by name";
        const std::unordered_map<std::string, std::size_t>::const_iterator e = p_.lookup_.enumIndex_.find(key + "::" + st.text(id));
        if (e == p_.lookup_.enumIndex_.end() || p_.lookup_.enums_[e->second].valueDependent)
            return "a value-dependent enumerator the made class does not hold by its name";
        const long long v = p_.lookup_.enums_[e->second].value;
        if (v < INT_MIN || v > INT_MAX) return "a value-dependent enumerator past int";
        (*values)[id.v] = static_cast<std::size_t>(v + 2147483648LL);     // valueShape's encoding
    }
    return std::string();
}

// A constant of type int as [expr.const] folds it from `params` and the const locals `consts`; false past int or a shape not here.
bool Templates::foldUnder(syntax::NodeId id, const std::map<std::string, int> &params,
                          const std::map<std::string, int> &consts, int depth, long long *out) const {
    const syntax::Tree &st = p_.syntaxTree_;
    const syntax::Node n = st.node(id);
    const std::string op = st.text(id);
    long long a = 0, b = 0;
    if (depth > 64) return false;
    if (n.kind == syntax::Kind::Name) {
        const std::unordered_map<std::uint32_t, Parser::Resolved>::const_iterator r = p_.resolutions_.find(id.v);
        const bool local = r != p_.resolutions_.end() && r->second.what == Parser::Resolved::Local;     // a const local: its initialiser
        if (r == p_.resolutions_.end() || (r->second.what != Parser::Resolved::Enumerator && !local)) return false;
        const std::map<std::string, int>::const_iterator p = local ? params.end() : params.find(op);
        if (p != params.end()) { *out = p->second; return true; }
        const std::map<std::string, int>::const_iterator c = consts.find(op);
        return c != consts.end() && foldUnder(syntax::NodeId(static_cast<std::uint32_t>(c->second)),
 params, consts, depth + 1, out);
    } else if (n.kind == syntax::Kind::IntLit) {
        const std::unordered_map<std::uint32_t, Parser::LiteralRead>::const_iterator lit = p_.literalTokens_.find(id.v);
        if (lit == p_.literalTokens_.end()) return false;
        const Token &t = lit->second.token;
        if (t.kind != TokenKind::Num || t.isFloat || t.isChar || t.suffixU || t.suffixL || t.suffixLL || t.value < 0) return false;
        *out = t.value;
    } else if ((n.kind == syntax::Kind::Paren || n.kind == syntax::Kind::Unary) && n.count == 1) {
        if (!foldUnder(st.child(id, 0), params, consts, depth + 1, &a)) return false;
        if (n.kind == syntax::Kind::Paren || op == "+") *out = a;
        else if (op == "-") *out = -a;
        else if (op == "~") *out = ~a;
        else if (op == "!") *out = !a;
        else return false;
    } else if (n.kind == syntax::Kind::Binary && n.count == 2) {
        if (!foldUnder(st.child(id, 0), params, consts, depth + 1, &a) || !foldUnder(st.child(id, 1), params, consts, depth + 1, &b)) return false;
        if ((op == "/" || op == "%") && (b == 0 || (a == INT_MIN && b == -1))) return false;
        if (op == "+") *out = a + b; else if (op == "-") *out = a - b; else if (op == "*") *out = a * b;
        else if (op == "/") *out = a / b; else if (op == "%") *out = a % b;
        else if (op == "&") *out = a & b; else if (op == "|") *out = a | b; else if (op == "^") *out = a ^ b;
        else if (op == "<") *out = a < b; else if (op == ">") *out = a > b; else if (op == "<=") *out = a <= b;
        else if (op == ">=") *out = a >= b; else if (op == "==") *out = a == b; else if (op == "!=") *out = a != b;
        else if (op == "&&") *out = a && b; else if (op == "||") *out = a || b;
        else return false;
    } else {
        return false;
    }
    return *out >= INT_MIN && *out <= INT_MAX;
}

static const char TemplateCallee[] =
    "a qualified or explicit-argument call a function template may answer, which the replay deduces or specializes";
static const char DependentArgument[] = "a call with a type-dependent argument or a dependent-name callee, resolved at the instantiation";

// [temp.nondep]: a call with no type-dependent part is bound at the definition, so the read's record is the replay's - here
// a named function of scalars that is no specialization; the rest replays by name. The callee's use is made in callsUsed.
std::string Templates::nondependentCall(syntax::NodeId call) const {
    const syntax::Tree &st = p_.syntaxTree_;
    const auto templateCallee = [&]() -> bool {
        const std::string written = st.text(st.child(call, 0)), name = written.substr(0, written.find('<'));
        const std::string::size_type cut = name.rfind("::");
        return fnTemplates_.count(cut == std::string::npos ? name : name.substr(cut + 2)) != 0;
    };
    for (std::uint32_t c = 0; c < st.node(call).count; c++) {
        if ((st.node(st.child(call, c)).marks & (syntax::TypeDependent | syntax::DependentName)) == 0) continue;
        if (st.node(st.child(call, 0)).kind != syntax::Kind::Name) return "a call through a value or a member with a type-dependent part";
        return templateCallee() ? TemplateCallee : DependentArgument;
    }
    const std::unordered_map<std::uint32_t, Parser::Resolved>::const_iterator r = p_.resolutions_.find(call.v);
    const syntax::Kind calleeKind = st.node(call).count == 0 ? syntax::Kind::Name : st.node(st.child(call, 0)).kind;
    if ((st.node(call).marks & (syntax::TypeDependent | syntax::DependentName)) != 0 || st.node(call).count == 0 ||
        (calleeKind != syntax::Kind::Name && calleeKind != syntax::Kind::Member) || r == p_.resolutions_.end() || r->second.what != Parser::Resolved::Call ||
        r->second.hasThis || r->second.type == nullptr || !r->second.type->isFunction())
        return "a call through a value, a member or a class, or one the read did not resolve";
    // R5-c step 19: `m_(x)` or `p->m_(x)`, a data member of non-dependent pointer-to-function type - the read's record.
    const std::unordered_map<std::uint32_t, Parser::Resolved>::const_iterator m = p_.resolutions_.find(st.child(call, 0).v);
    const bool viaMember = r->second.indirect && m != p_.resolutions_.end() && m->second.what == Parser::Resolved::Member &&
                           m->second.type != nullptr && !p_.dependentType(m->second.type) && !p_.dependentType(r->second.type);
    if (r->second.indirect ? !viaMember : r->second.symbol.empty() || calleeKind == syntax::Kind::Member)
        return "a call through a value, a member or a class, or one the read did not resolve";
    const Type &f = *r->second.type;
    bool scalars = !f.isVariadicFn() && (f.returns()->isVoid() || f.returns()->isScalar()), byReference = false;
    for (const Type *q : f.params()) {     // `std::remove(b, e, &r)`: a template's `const T &` of a scalar, deduced as it is requested
        const bool held = q->isReference() && !q->isRValueReference() && q->referent()->isScalar();
        scalars = scalars && (q->isScalar() || held), byReference = byReference || held;
    }
    std::vector<const Type *> fixed;
    if (!scalars && templateCallee() && fixedArguments(call, &fixed)) return TemplateCallee;
    if (!scalars || (byReference && !templateCallee())) return "a call of a function over a class, a reference or variadic arguments";
    for (std::size_t q = 0; !viaMember && q < specializations_.size(); q++)
        if (specializations_[q].symbol == r->second.symbol) return "a call of a specialization, which the replay asks for";
    // `value(&head_)`: a function template the read deduced is no specialization the read made - the replay asks for it.
    return templateCallee() ? TemplateCallee : std::string();
}

// R5-c's census, counts only: a DependentArgument call's callee the read did not mark a dependent name - its written form,
// else its first dependent argument by kind, by mark and, for a name, by what the read resolved it to.
std::string Templates::dependentArgumentCause(syntax::NodeId call) const {
    const syntax::Tree &st = p_.syntaxTree_;
    const std::string &written = st.text(st.child(call, 0));
    if (written.find('<') != std::string::npos) return p_.isClassTemplate(written.substr(0, written.find('<'))) ? " - a class template-id's functional cast, a class prvalue its constructor builds" : " - the callee with explicit template arguments";
    if (written.find("::") != std::string::npos) return " - the callee qualified, its lookup not recorded";
    if ((st.node(st.child(call, 0)).marks & syntax::DependentName) != 0) return " - the callee a dependent name";
    for (std::uint32_t c = 1; c < st.node(call).count; c++) {
        const syntax::NodeId a = st.child(call, c);
        const std::uint32_t marks = st.node(a).marks;
        if ((marks & (syntax::TypeDependent | syntax::DependentName)) == 0) continue;
        std::string why = std::string(" - an argument ") + ((marks & syntax::TypeDependent) != 0 ? "type-dependent" : "a dependent name only") +
                          ": a " + syntax::kindName(st.node(a).kind);
        const std::unordered_map<std::uint32_t, Parser::Resolved>::const_iterator r = p_.resolutions_.find(a.v);
        if (st.node(a).kind == syntax::Kind::Name)
            why += r == p_.resolutions_.end() ? ", unresolved" : r->second.what == Parser::Resolved::Local ? ", a local"
                 : r->second.what == Parser::Resolved::Member ? ", a data member" : ", resolved otherwise";
        return why;
    }
    return " - no argument marked";
}

// [temp.dep.candidate]: an unqualified dependent-name call is resolved at the instantiation over what the definition's lookup
// found and ADL's, which an arithmetic argument has none of ([basic.lookup.argdep]/2), ranked as any call (Overload::bestViable).
std::string Templates::dependentCall(syntax::NodeId call, const Substituted &s, const std::map<std::uint32_t, std::size_t> &calls,
                                     std::size_t *chosen) {
    const syntax::Tree &st = p_.syntaxTree_;
    if (st.node(call).count == 0) return nondependentCall(call);
    const syntax::NodeId callee = st.child(call, 0);
    if (st.node(callee).kind != syntax::Kind::Name || (st.node(callee).marks & syntax::DependentName) == 0 ||
        st.text(callee).find_first_of(":<") != std::string::npos) {
        const std::string why = nondependentCall(call);
        if (why == DependentArgument && p_.qualifiedFound_.count(callee.v) != 0) return qualifiedCall(call, s, calls, chosen);
        return why == TemplateCallee ? templateCandidates(call, s, &calls) : why == DependentArgument ? why + dependentArgumentCause(call) : why;
    }
    const std::vector<std::string> found = st.foundSymbols(callee);
    std::vector<std::size_t> set;
    for (std::size_t i = 0; i < found.size(); i++) {
        if (found[i].empty()) return templateCandidates(call, s, &calls);
        std::size_t q = 0;
        while (q < p_.lookup_.functions_.size() && p_.lookup_.functions_[q].symbol != found[i]) q++;
        const Signature &f = p_.lookup_.functions_[q < p_.lookup_.functions_.size() ? q : 0];
        if (q == p_.lookup_.functions_.size() || !f.owner.empty()) return "a dependent-name call the definition's lookup found a member (or no recorded function) for";
        const char *why = f.variadic || f.deleted || p_.overload_.leastArguments(f) != f.params.size() ? "a dependent-name call of a function with a default, variadic arguments or deleted" : !(f.returns->isVoid() || f.returns->isScalar()) ? "a dependent-name call of a function returning a class or a reference" : nullptr;
        for (std::size_t k = 0; why == nullptr && k < f.params.size(); k++) why = f.params[k]->isScalar() ? nullptr : "a dependent-name call of a function over a class or a reference";
        if (why != nullptr) return why;
        set.push_back(q);
    }
    if (set.empty()) return adlOnlyCall(call, s, calls, chosen);
    std::vector<std::size_t> viable;
    std::vector<std::vector<Rank> > ranks;
    std::vector<const Type *> given;
    std::vector<const Type *> argTypes;     // each typed as a call's argument; a pointer to a fundamental type has no namespace either
    const std::string typed = callArgTypes(call, s, &calls, &argTypes);
    if (!typed.empty()) return "a dependent-name call over an argument the instantiation does not type here: " + typed;
    bool searched = false;     // `lfBuilt(this, "C")`: a pointer to a class, whose namespaces ADL searches (asked below)
    for (const Type *&a : argTypes) {
        if ((a->isReference() ? a->referent() : a)->isArray()) a = p_.types_.pointerTo((a->isReference() ? a->referent() : a)->pointee());     // [conv.array]
        const Type *t = (a->isReference() ? a->referent() : a)->unqualified();
        const Type *to = t->isPointer() ? t->pointee()->unqualified() : nullptr;
        if (t->isPointer() && to->isStructOrUnion() && to->isComplete() && !p_.dependentType(to)) searched = true;
        else if ((!t->isArithmetic() || t->isEnumeration()) && (to == nullptr || !(to->isVoid() || (to->isArithmetic() && !to->isEnumeration()))))
            return "a dependent-name call over an argument whose type ADL would search";
        given.push_back(t);
    }
    const std::string adds = searched ? adlAdds(st.text(callee), given, set) : std::string();
    if (!adds.empty()) return adds;
    for (std::size_t k = 0; k < set.size(); k++) {
        const Signature &f = p_.lookup_.functions_[set[k]];
        if (f.params.size() != given.size()) continue;
        std::vector<Rank> rank;
        for (std::size_t q = 0; q < given.size() && (rank.empty() || rank.back() != Rank::None); q++) {
            RankedArgument a;
            a.type = given[q]->id();
            a.lvalue = argTypes[q]->isReference();
            rank.push_back(p_.overload_.rankArgument(a, f.params[q]));
        }
        if (rank.empty() || rank.back() != Rank::None) viable.push_back(set[k]), ranks.push_back(rank);
    }
    const int best = viable.empty() ? -1 : p_.overload_.bestViable(viable, ranks, given, false);
    if (best < 0) return "a dependent-name call with no best candidate, which the replay refuses";
    const Signature &f = p_.lookup_.functions_[viable[static_cast<std::size_t>(best)]];
    for (std::size_t q = 0; q < given.size(); q++) {     // `h(&t)` to a base at an offset: the replay lays its null test's slot
        const Type *to = given[q]->isPointer() ? given[q]->pointee()->unqualified() : nullptr;
        const Type *into = f.params[q]->isPointer() ? f.params[q]->pointee()->unqualified() : nullptr;
        if (to != nullptr && to->isStructOrUnion() && (into == nullptr || (!into->isVoid() && into != to)))
            return "a dependent-name call converting a pointer to a class to another pointer, which the replay adjusts";
    }
    *chosen = viable[static_cast<std::size_t>(best)];
    return std::string();
}

static const char DeducedCall[] = "a call a function template answers, deduced at the instantiation";
static const char NotChosen[] = "a call a function template may answer over a call whose function the body and the read have not chosen";

// An argument's value category by its form ([expr.unary.op]/1, [expr.prim.paren]): 1 an lvalue, 0 a prvalue, -1 not decided here.
static int argumentCategory(const syntax::Tree &st, syntax::NodeId a) {
    static const char *const prvalues[] = { "+", "-", "*", "/", "%", "<<", ">>", "<", ">", "<=", ">=", "==", "!=", "&", "|", "^",
                                            "&&", "||" };
    const syntax::Kind k = st.node(a).kind;
    const std::string &op = st.text(a);
    if (k == syntax::Kind::Paren && st.node(a).count == 1) return argumentCategory(st, st.child(a, 0));
    if (k == syntax::Kind::IntLit || k == syntax::Kind::FloatLit || k == syntax::Kind::CharLit || k == syntax::Kind::This) return 0;
    if (k == syntax::Kind::StringLit) return 1;     // [expr.prim.literal]/1
    if (k == syntax::Kind::WordLit && (op == "true" || op == "false" || op == "nullptr")) return 0;     // [lex.bool], [lex.nullptr]
    if (k == syntax::Kind::Cast && st.node(a).count == 0) return 0;     // `T()`, no operand: a prvalue ([expr.type.conv]/2)
    if (k == syntax::Kind::Unary && st.node(a).count == 1) return op == "*" ? 1 : op == "&" || op == "-" || op == "+" || op == "!" || op == "~" ? 0 : -1;
    if (k == syntax::Kind::Member && st.node(a).count == 1)      // `p->m` names an object; `o.m` one where `o` is a name or `o.n` such an object
        return op.compare(0, 2, "->") == 0 || (op.compare(0, 1, ".") == 0 && (st.node(st.child(a, 0)).kind == syntax::Kind::Name ||
                                                                              argumentCategory(st, st.child(a, 0)) == 1)) ? 1 : -1;
    for (std::size_t q = 0; k == syntax::Kind::Binary && st.node(a).count == 2 && q < sizeof prvalues / sizeof *prvalues; q++)
        if (op == prvalues[q]) return 0;
    return -1;
}

// R5: a name of an object - a data member (implicit `this`), a static member or a global - an lvalue, or `m[i]` of such a name
// or a local, built in over a pointer or an array as the binding types it ([expr.prim.id]/2, [expr.sub]/1); else -1.
int Templates::objectCategory(syntax::NodeId a) {
    const syntax::Tree &st = p_.syntaxTree_;
    if (st.node(a).kind == syntax::Kind::Subscript && st.node(a).count == 2) {     // `v[i]`, the read's operator[] returning `T &`
        const std::unordered_map<std::uint32_t, Parser::Resolved>::const_iterator e = p_.resolutions_.find(a.v);
        const Type *f = e != p_.resolutions_.end() && e->second.what == Parser::Resolved::Call ? e->second.type : nullptr;
        if (f != nullptr && f->isFunction() && !p_.dependentType(f) && f->returns()->isReference() && !f->returns()->isRValueReference()) return 1;
    }
    if (st.node(a).kind == syntax::Kind::Member && st.node(a).count == 1 && st.text(a).compare(0, 1, ".") == 0) {
        // [expr.ref]/4: `v[i].m` of a class no binding changes, the read's operator[] returning an lvalue reference - an lvalue
        syntax::NodeId o = st.child(a, 0);
        while (st.node(o).kind == syntax::Kind::Paren && st.node(o).count == 1) o = st.child(o, 0);
        const std::unordered_map<std::uint32_t, Parser::Resolved>::const_iterator m = p_.resolutions_.find(a.v), e = p_.resolutions_.find(o.v);
        const Type *f = st.node(o).kind == syntax::Kind::Subscript && e != p_.resolutions_.end() && e->second.what == Parser::Resolved::Call ? e->second.type : nullptr;
        return m != p_.resolutions_.end() && m->second.what == Parser::Resolved::Member && m->second.type != nullptr && !p_.dependentType(m->second.type) &&
               f != nullptr && f->isFunction() && !p_.dependentType(f) && f->returns()->isReference() && !f->returns()->isRValueReference() ? 1 : -1;
    }
    const bool element = st.node(a).kind == syntax::Kind::Subscript && st.node(a).count == 2;
    const syntax::NodeId of = element ? st.child(a, 0) : a;
    const std::unordered_map<std::uint32_t, Parser::Resolved>::const_iterator r = p_.resolutions_.find(of.v);
    // R5 (m8r5k5): `o.m[i]`, `p->m[i]` - a member access's element, built in where the binding types the access a pointer or an array.
    const bool access = element && st.node(of).kind == syntax::Kind::Member && st.node(of).count == 1;
    if (!access && (st.node(of).kind != syntax::Kind::Name || r == p_.resolutions_.end())) return -1;
    const Parser::Resolved::What w = access ? Parser::Resolved::Member : r->second.what;
    if (!element && w == Parser::Resolved::Enumerator) return 0;     // [expr.prim.id.unqual]/2: an enumerator is a prvalue
    if (!element) return w == Parser::Resolved::Member || w == Parser::Resolved::StaticMember || w == Parser::Resolved::Global ? 1 : -1;
    if (w != Parser::Resolved::Member && w != Parser::Resolved::StaticMember && w != Parser::Resolved::Global && w != Parser::Resolved::Local) return -1;
    const Type *b = p_.types_.type(Typer(p_).typeUnder(of, " argument"));
    if (b != nullptr && b->isReference()) b = b->referent();
    return b != nullptr && (b->isPointer() || b->isArray()) ? 1 : -1;
}

// What a call passed returns by its record (the body's, asked first, or the read's), in `*t`; else why not - an xvalue (`T &&`)
// or void replays.
std::string Templates::chosenReturn(syntax::NodeId a, const std::map<std::uint32_t, std::size_t> *calls, const Type **t) {
    if (calls == nullptr) return DeducedCall;
    const std::unordered_map<std::uint32_t, Parser::Resolved>::const_iterator r = p_.resolutions_.find(a.v);
    const std::map<std::uint32_t, std::size_t>::const_iterator k = calls->find(a.v);
    *t = nullptr;
    const std::string fixed = k == calls->end() && r != p_.resolutions_.end() ? nondependentCall(a) : std::string("-");
    bool deduced = fixed == TemplateCallee && r->second.type != nullptr && r->second.type->isFunction() && !p_.dependentType(r->second.type);
    for (std::uint32_t c = 0; deduced && c < p_.syntaxTree_.node(a).count; c++)     // `std::remove(b, e, &r)`: deduced at the definition
        deduced = (p_.syntaxTree_.node(p_.syntaxTree_.child(a, c)).marks & (syntax::TypeDependent | syntax::DependentName)) == 0;
    if (k != calls->end()) *t = p_.lookup_.functions_[k->second].returns;
    else if ((fixed.empty() || deduced) && r->second.what == Parser::Resolved::Call) *t = r->second.type->returns();
    if (*t == nullptr) return NotChosen;
    if ((*t)->isRValueReference() || (*t)->isVoid()) return "a call a function template may answer over a call returning an rvalue reference or nothing";
    return std::string();
}

// R5-d step 8: `c ? x : y` passed, as the body's conditionalShape takes it (its arms by armUnder), an arm that is a call one
// the body or the read chose (chosenReturn) and no other call in it; a prvalue - two lvalue arms replay. Else why not.
std::string Templates::conditionalArgument(syntax::NodeId a, const Substituted &s, const std::map<std::uint32_t, std::size_t> &calls,
                                           const Type **t) {
    const syntax::Tree &st = p_.syntaxTree_;
    for (std::vector<syntax::NodeId> work(1, a); !work.empty(); ) {
        const syntax::NodeId id = work.back();
        work.pop_back();
        const bool arm = id.v == st.child(a, 1).v || id.v == st.child(a, 2).v;
        if (st.node(id).kind == syntax::Kind::Call && !arm) return "a call a function template may answer over an argument that holds a call";
        const std::string why = st.node(id).kind == syntax::Kind::Call ? chosenReturn(id, &calls, t) : std::string();
        if (!why.empty()) return why;
        for (std::uint32_t k = 0; st.node(id).kind != syntax::Kind::Call && k < st.node(id).count; k++) work.push_back(st.child(id, k));
    }
    static const std::map<std::uint32_t, const Type *> noMembers;
    std::string shape;
    const std::string why = conditionalShape(a, s, calls, noMembers, &shape);
    if (!why.empty()) return "a call a function template may answer over " + why;
    bool lx = false, ly = false;
    const Type *x = armUnder(st.child(a, 1), s, calls, noMembers, &lx), *y = armUnder(st.child(a, 2), s, calls, noMembers, &ly);
    if (x->unqualified() != y->unqualified() && (x->isArray() || x->isFunction() || y->isArray() || y->isFunction()))
        x = p_.decayedType(x), y = p_.decayedType(y), lx = ly = false;     // as conditionalShape took them
    if (lx && ly && x->unqualified() == y->unqualified() && (x->isScalar() || x->isEnumeration())) {
        *t = p_.types_.referenceTo(x->isConst() ? x : y);     // [expr.cond]/4: the other arm binds to a reference to the const one
        return std::string();
    }
    if (x->isVoid()) return "a call a function template may answer over a 'conditional' of two void arms";
    // Lvalue arms of two types bind no reference to each other ([expr.cond]/4): they meet as prvalues, as /6 converts them.
    const Type *null = pointerBesideNull(st, a, x, y);
    *t = x->unqualified() == y->unqualified() ? x->unqualified() : x->isArithmetic() && y->isArithmetic() ? p_.usualArithmetic(x, y)
       : null != nullptr ? null : p_.compositePointer(x, y);     // [expr.cond]/6: conditionalShape took two pointers only where they have one
    if (*t == nullptr) return "a call a function template may answer over a 'conditional' of two lvalue arms of types /6 does not meet";
    return std::string();
}

// A call's arguments as deductionArgType gives them, typed under the binding: an lvalue as a reference to its type, a prvalue
// as its type - a local by its record, any other form the typed tree's (Typer::typeUnder); else why not.
std::string Templates::callArgTypes(syntax::NodeId call, const Substituted &s, const std::map<std::uint32_t, std::size_t> *calls,
                                    std::vector<const Type *> *argTypes, std::uint32_t first, bool temporaries, std::vector<std::size_t> *xvalues) {
    const syntax::Tree &st = p_.syntaxTree_;
    for (std::uint32_t c = first; c < st.node(call).count; c++) {
        const syntax::NodeId a = st.child(call, c);
        const std::unordered_map<std::uint32_t, Parser::Resolved>::const_iterator r = p_.resolutions_.find(a.v);
        const std::map<std::uint32_t, std::size_t>::const_iterator made = calls != nullptr ? calls->find(a.v) : std::map<std::uint32_t, std::size_t>::const_iterator();
        const Type *t = nullptr;
        if (plainsHeld_ != nullptr && st.node(a).kind == syntax::Kind::Call && plainsHeld_->count(a.v) != 0) {
            argTypes->push_back(plainsHeld_->at(a.v));     // R5: `__sort_less<T>()`, a class prvalue of its zeroed bytes
            continue;
        }
        if (temporaries && calls != nullptr && st.node(a).kind == syntax::Kind::Call && made != calls->end() && boundTemporary(made->second) != nullptr) {
            const Signature &ctor = p_.lookup_.functions_[made->second];     // R5 (m8r5e39): memberTypeTemporary's class prvalue
            for (std::size_t q = 0; q < ctor.params.size() && q + 1 < st.node(a).count; q++)
                if (ctor.params[q]->isReference() && !ctor.params[q]->referent()->unqualified()->isScalar() &&     // m8r5e42: a scalar's laid
                    argumentCategory(st, st.child(a, static_cast<std::uint32_t>(q + 1))) == 0 &&
                    !valueInitBound(st.child(a, static_cast<std::uint32_t>(q + 1)), ctor.params[q]))     // m8r5e81: `V()`'s laid
                    return "a class prvalue whose constructor binds a prvalue by its own temporary, a slot the replay lays apart";
            argTypes->push_back(boundTemporary(made->second));     // m8r5e85: map:97's block slot, a declaration's flush (layFrame's 'X')
            continue;
        } else if (st.node(a).kind == syntax::Kind::Name && r != p_.resolutions_.end() && r->second.what == Parser::Resolved::Local && r->second.type != nullptr) {
            t = need(s, r->second.type).type;
            const Type *held = t == nullptr || p_.dependentType(t) ? autoLocalType(a, s, false) : nullptr;     // m8r5k45: `std::move(held)`
            if (held != nullptr) t = held;
            t = t->isReference() && !t->isRValueReference() ? t : p_.types_.referenceTo(t->isReference() ? t->referent() : t);     // a named `T &&` an lvalue
        } else if (st.node(a).kind == syntax::Kind::Call || ((st.node(a).kind == syntax::Kind::Unary || st.node(a).kind == syntax::Kind::Postfix) &&
                                                             calls != nullptr && calls->count(a.v) != 0)) {
            // A call passed, or a `*a` boundUnary chose, is what its record returns (chosenReturn): `T &` an lvalue of T, a scalar's
            // `T &&` an xvalue travelling as T, its cv kept (deductionArgType's), any other a prvalue, a scalar's cv dropped ([expr]/6).
            const std::string why = chosenReturn(a, calls, &t);
            const bool xvalue = t != nullptr && t->isRValueReference() && t->referent()->unqualified()->isScalar();
            // [over.ics.rank]/3.2.3: a non-const class's xvalue ranked as its rvalue, bound where a reference takes it as it is
            const bool moved = xvalues != nullptr && t != nullptr && t->isRValueReference() && !t->referent()->isConst() &&
                               t->referent()->isStructOrUnion() && t->referent()->isComplete() && t->referent()->kind() != Kind::Union;
            if (!why.empty() && !xvalue && !moved) return why;
            if (moved) xvalues->push_back(argTypes->size());
            if (xvalue || moved) t = t->referent();
            else if (!t->isReference() && !t->unqualified()->isStructOrUnion()) t = t->unqualified();
        } else if (calls != nullptr && st.node(a).kind == syntax::Kind::Conditional && st.node(a).count == 3) {
            const std::string why = conditionalArgument(a, s, *calls, &t);
            if (!why.empty()) return why;
        } else if (thisClass(a, s) != nullptr) {
            t = p_.types_.pointerTo(thisClass(a, s));     // [expr.prim.this]: a prvalue, cv as the member function's
        } else if (temporaries && classCastTarget(a, s) != nullptr) {
            t = classCastTarget(a, s);     // R5: `C(e)`, a class prvalue its converting constructor builds (classCastTemporary)
        } else if (st.node(a).kind == syntax::Kind::New && p_.newFacts_.count(a.v) != 0 && p_.newFacts_.at(a.v).made != nullptr &&
                   !p_.newFacts_.at(a.v).array) {
            const Substitution m = need(s, p_.newFacts_.at(a.v).made);     // `new T(f(v))`: a prvalue `T *`, whatever it calls
            if (!m.carried() || m.type == nullptr || p_.dependentType(m.type)) return "a call a function template may answer over a 'new' of a type the binding does not carry";
            t = p_.types_.pointerTo(m.type);
        } else {
            // No request's argument holds another but as itself (the case above, ordered by its node), nor any call - but a built-in
            // binary prvalue over calls the body or the read chose (`p() + pos`, R5 m8r5k26), which the typed tree types below.
            const Type *base = nullptr;     // `p()[i]`: built in over the pointer a chosen call returns, an lvalue ([expr.sub]/1)
            const bool element = calls != nullptr && st.node(a).kind == syntax::Kind::Subscript && st.node(a).count == 2 &&
                                 st.node(st.child(a, 0)).kind == syntax::Kind::Call && calls->count(a.v) == 0 && chosenReturn(st.child(a, 0), calls, &base).empty() &&
                                 base != nullptr && base->unqualified()->isPointer();
            syntax::NodeId of = st.node(a).kind == syntax::Kind::Member && st.node(a).count == 1 && st.text(a).compare(0, 1, ".") == 0 ? st.child(a, 0) : syntax::NodeId();
            while (of.valid() && st.node(of).kind == syntax::Kind::Paren && st.node(of).count == 1) of = st.child(of, 0);
            const Type *ar = nullptr;
            if (calls != nullptr && of.valid() && st.node(of).kind == syntax::Kind::Subscript && calls->count(of.v) != 0) ar = p_.lookup_.functions_[calls->at(of.v)].returns;
            const bool ofElement = ar != nullptr && ar->isReference() && !ar->isRValueReference();     // `s[k].ins`: of the operator[] the walk chose
            const Type *castTo = st.node(a).kind == syntax::Kind::Cast && st.node(a).count == 1 && p_.refCastTypes_.count(a.v) == 0 &&
                                 p_.castTypes_.count(a.v) != 0 ? need(s, p_.castTypes_.at(a.v)).type : nullptr;
            const bool scalarCast = castTo != nullptr && !p_.dependentType(castTo) && castTo->isArithmetic();     // `static_cast<rep>(d.count() * k)`, a prvalue
            const bool overChosen = calls != nullptr && ((argumentCategory(st, a) == 0 && st.node(a).kind == syntax::Kind::Binary) || scalarCast || element || ofElement);
            for (std::vector<syntax::NodeId> work(1, a); !work.empty(); ) {
                const syntax::NodeId id = work.back();
                work.pop_back();
                const Type *ct = nullptr;
                if (st.node(id).kind == syntax::Kind::Call && (!overChosen || !chosenReturn(id, calls, &ct).empty()))
                    return "a call a function template may answer over an argument that holds a call";
                for (std::uint32_t k = 0; st.node(id).kind != syntax::Kind::Call && k < st.node(id).count; k++) work.push_back(st.child(id, k));
            }
            int lvalue = argumentCategory(st, a);
            Bound under;
            under.s = s;
            if (overChosen) under.calls = *calls;
            if (arrowsHeld_ != nullptr) under.arrows = *arrowsHeld_;     // `pad->second * k`: the body's operator-> its walk chose
            const std::map<std::string, Bound>::const_iterator outer = bound_.find(" argument");     // an `auto` local's type asked inside (returnedByFixed)
            const Bound held = outer != bound_.end() ? outer->second : Bound();
            const bool nested = outer != bound_.end();
            const auto restore = [&]() { if (nested) bound_[" argument"] = held; else bound_.erase(" argument"); };
            bound_[" argument"] = under;
            if (lvalue < 0) lvalue = element || ofElement ? 1 : objectCategory(a);
            if (lvalue < 0 && st.node(a).kind == syntax::Kind::Cast && st.node(a).count == 1) {     // `(const T *)p`: a prvalue ([expr.cast]/1)
                const std::unordered_map<std::uint32_t, const Type *>::const_iterator c = p_.castTypes_.find(a.v);
                const Substitution to = c != p_.castTypes_.end() && c->second != nullptr && !c->second->isReference() ? need(s, c->second) : Substitution{ nullptr, "", nullptr };
                if (to.carried() && to.type != nullptr && !to.type->isReference() && to.type->unqualified()->isScalar()) lvalue = 0;
            }
            if (lvalue < 0) {
                restore();
                return std::string("a call a function template may answer over an argument whose value category the read does not decide here: a ") +
                       syntax::kindName(st.node(a).kind);
            }
            t = p_.types_.type(Typer(p_).typeUnder(a, " argument"));
            restore();
            if (t == nullptr || t->isReference()) return "a call a function template may answer over an argument the typed tree does not type";
            t = lvalue == 1 ? p_.types_.referenceTo(t) : t->unqualified();
        }
        // Every argument's namespaces searched as the replay's (Overload::candidateSet); a class prvalue's temporary replays.
        const Type *u = (t->isReference() ? t->referent() : t)->unqualified();
        // R5 (m8r5e79): `V()` of a class with no destructor, a prvalue the lowering materialises (map:97's `value_type(k, V())`)
        const bool valueInit = st.node(a).kind == syntax::Kind::Cast && st.node(a).count == 0 && u->isStructOrUnion();
        const bool converted = temporaries && !u->hasDestructor() && classCastTarget(a, s) == u;     // `C(e)`'s, the same
        const bool xvalue = xvalues != nullptr && !xvalues->empty() && xvalues->back() == argTypes->size();     // `std::move(v)`, marked above
        const bool returned = temporaries && calls != nullptr && st.node(a).kind == syntax::Kind::Call && u->isStructOrUnion() && u->isComplete() &&
                              !u->hasDestructor() && !u->nonTrivialCopy() && !u->polymorphic() && !u->hasVirtualBase();     // `P(f(v), true)`: a trivial class f returns
        if (!u->isScalar() && !(u->isStructOrUnion() && t->isReference()) && !(scalarArray(u) && t->isReference() && !t->isRValueReference()) && !valueInit && !converted && !xvalue && !returned)
            return "a call a function template may answer over an array or a class prvalue, which a temporary or a decay would answer";
        argTypes->push_back(t);
    }
    return std::string();
}

// [temp.nondep]: a call with no dependent part anywhere in it, the function template specialization the read deduced for it - each
// argument as that specialization's parameter takes it, an lvalue of the referent for `T &`, a prvalue for `T &&` and by value.
bool Templates::fixedArguments(syntax::NodeId call, std::vector<const Type *> *argTypes) const {
    const syntax::Tree &st = p_.syntaxTree_;
    for (std::vector<syntax::NodeId> work(1, call); !work.empty(); ) {
        const syntax::NodeId id = work.back();
        work.pop_back();
        if ((st.node(id).marks & (syntax::TypeDependent | syntax::DependentName | syntax::ValueDependent)) != 0) return false;
        for (std::uint32_t c = 0; c < st.node(id).count; c++) work.push_back(st.child(id, c));
    }
    const std::unordered_map<std::uint32_t, Parser::Resolved>::const_iterator r = p_.resolutions_.find(call.v);
    if (r == p_.resolutions_.end() || r->second.what != Parser::Resolved::Call || r->second.hasThis || r->second.indirect || r->second.type == nullptr ||
        !r->second.type->isFunction() || r->second.type->isVariadicFn() || p_.dependentType(r->second.type) ||
        r->second.type->params().size() + 1 != st.node(call).count)
        return false;
    for (const Type *q : r->second.type->params())
        argTypes->push_back(q->isReference() && !q->isRValueReference() ? q : q->isReference() ? q->referent() : q->unqualified());
    return true;
}

// [temp.deduct.call]: the function templates a call reaches, deduced from the bound argument types as the replay's call
// deduces them (deduceTemplateArguments); the specialization is requested once the body's shape is known (requestCall).
std::string Templates::templateCandidates(syntax::NodeId call, const Substituted &s, const std::map<std::uint32_t, std::size_t> *calls) {
    const syntax::Tree &st = p_.syntaxTree_;
    const std::string spelled = st.text(st.child(call, 0)), written = spelled.substr(0, spelled.find('<'));
    std::vector<const Type *> explicitTypes;
    if (written != spelled) {
        const std::string why = explicitUnder(call, s, &explicitTypes);
        if (!why.empty()) return why;
    }
    std::vector<const Type *> argTypes;
    bool element = false;     // `f(w, p()[i])`: an element of what a chosen call returns, typed by the body's record of it
    for (std::uint32_t c = 1; calls != nullptr && c < st.node(call).count; c++) {
        const syntax::NodeId a = st.child(call, c);
        if (st.node(a).kind == syntax::Kind::Call) element = false, c = st.node(call).count;
        else if (st.node(a).kind == syntax::Kind::Subscript && st.node(a).count == 2 && st.node(st.child(a, 0)).kind == syntax::Kind::Call) element = true;
    }
    std::string why = callArgTypes(call, s, element ? calls : nullptr, &argTypes);
    if (!why.empty() && why != DeducedCall && (argTypes.clear(), fixedArguments(call, &argTypes))) why.clear();
    if (!why.empty()) return why;      // DeducedCall where an argument is a call: deduced as it is requested
    const std::string::size_type cut = written.rfind("::");
    std::string scope = cut == std::string::npos ? std::string() : written.substr(0, cut), ns;
    if (scope.compare(0, 2, "::") == 0) scope.erase(0, 2);
    const std::vector<TemplateDecl> reached = templatesNamed(cut == std::string::npos ? written : written.substr(cut + 2), scope, &ns);
    for (std::size_t k = 0; k < reached.size(); k++) {
        std::vector<const Type *> binding;
        std::vector<long long> values;
        Packs packs;
        std::string ignored;
        if (explicitTypes.size() > reached[k].params.size()) continue;
        if (!explicitTypes.empty()) binding = explicitTypes, binding.resize(reached[k].params.size(), nullptr), values.assign(reached[k].params.size(), 0);
        if (deduceTemplateArguments(reached[k], argTypes, &binding, &values, &packs, &ignored, explicitTypes.size())) return DeducedCall;
    }
    return "a call no function template it reaches deduces for, which the replay resolves or refuses";
}

// [temp.arg.explicit]: a call's written list, each type the read noted under `s` - none dependent after it - or why not.
std::string Templates::explicitUnder(syntax::NodeId call, const Substituted &s, std::vector<const Type *> *written) {
    const std::unordered_map<std::uint32_t, std::vector<const Type *> >::const_iterator e = p_.explicitArgs_.find(p_.syntaxTree_.child(call, 0).v);
    if (e == p_.explicitArgs_.end()) return "an explicit-argument call of a function template, which the replay specializes";
    for (const Type *t : e->second) {
        const Substitution u = need(s, t);
        if (!u.carried() || u.type == nullptr || p_.dependentType(u.type)) return "an explicit-argument call whose written types the binding does not carry";
        written->push_back(u.type);
    }
    return std::string();
}

// What a type parameter bound to `t` reaches: the class or scalar itself, or what an lvalue reference to one refers to.
static const Type *boundTo(const Type *t) { return (t->isReference() ? t->referent() : t)->unqualified(); }

// The class a member body is made in: the read class last in a Substituted's map, and what it is bound to; else null.
static const Type *madeIn(const std::vector<const Type *> &from, const std::vector<const Type *> &to) {
    return !from.empty() && !to.empty() && from.back()->isStructOrUnion() ? boundTo(to.back()) : nullptr;
}

// A parameter of the binding (a Substituted's `to`) is bound to a class (boundObject's `classBound`).
static bool classBoundIn(const std::vector<const Type *> &to) {
    bool classBound = false;
    for (std::size_t q = 0; q < to.size(); q++) classBound = classBound || boundTo(to[q])->isStructOrUnion();
    return classBound;
}

// Each parameter of `f` a scalar by value, or a reference binding its lvalue argument of the same type as it is - a class's by `&`;
// with `temporaries`, a `const T &` or `T &&` binding a scalar prvalue of T by the temporary it makes ([dcl.init.ref]/5.2.1.1), or
// an arithmetic value of another type by the temporary its conversion makes ([dcl.init.ref]/5.4.2).
static bool bindsAsItIs(const Signature &f, const std::vector<const Type *> &argTypes, bool temporaries = false, bool copies = false,
                        const std::vector<std::size_t> *moved = nullptr, bool built = false) {
    for (std::size_t k = 0; k < f.params.size() && k < argTypes.size(); k++) {
        const Type *given = (argTypes[k]->isReference() ? argTypes[k]->referent() : argTypes[k])->unqualified();
        // a class's xvalue by value of its own class, moved into the parameter by its move constructor
        if (moved != nullptr && std::find(moved->begin(), moved->end(), k) != moved->end() && !f.params[k]->isReference() &&
            f.params[k]->unqualified() == given)
            continue;
        // R5 (m8r5e51): with `copies`, a class lvalue by value copied by its bytes - algorithm's `Less less` passed on
        if (copies && argTypes[k]->isReference() && !f.params[k]->isReference() && f.params[k]->unqualified() == given &&
            given->isStructOrUnion() && given->isComplete() && !given->polymorphic() && !given->hasVirtualBase() &&
            !given->hasDestructor() && !given->nonTrivialCopy())
            continue;
        // a class prvalue by value of its own trivially copied class: the parameter is that object ([class.copy]/31)
        if (!argTypes[k]->isReference() && !f.params[k]->isReference() && f.params[k]->unqualified() == given && given->isStructOrUnion() &&
            given->isComplete() && !given->polymorphic() && !given->hasVirtualBase() && ((built && given->nonTrivialCopy()) || (!given->hasDestructor() && !given->nonTrivialCopy())))
            continue;
        // R5 (m8r5e39): a class prvalue (callArgTypes' temporaries) bound by the temporary it is, [dcl.init.ref]/5.2.1.1
        if (!argTypes[k]->isReference() && given->isStructOrUnion() && f.params[k]->isReference() &&
            (f.params[k]->isRValueReference() || f.params[k]->referent()->isConst()) && f.params[k]->referent()->unqualified() == given)
            continue;
        if (temporaries && !argTypes[k]->isReference() && given->isScalar() && f.params[k]->isReference() &&
            (f.params[k]->isRValueReference() || f.params[k]->referent()->isConst()) && f.params[k]->referent()->unqualified() == given)
            continue;
        const Type *to = f.params[k]->isReference() ? f.params[k]->referent()->unqualified() : nullptr;
        if (temporaries && to != nullptr && (f.params[k]->isRValueReference() || f.params[k]->referent()->isConst()) && to != given &&
            to->isArithmetic() && !to->isEnumeration() && given->isArithmetic() && !given->isEnumeration())
            continue;
        if (f.params[k]->isReference() ? !argTypes[k]->isReference() || f.params[k]->referent()->unqualified() != given ||
                                             (!given->isScalar() && f.params[k]->isRValueReference())
                                       : !f.params[k]->isScalar()) return false;
    }
    return true;
}

// m8r5e54: the first parameter of `f` bindsAsItIs refuses, by its shape - the census's split of requestCall's row.
static std::string unboundShape(const Signature &f, const std::vector<const Type *> &argTypes) {
    for (std::size_t k = 0; k < f.params.size(); k++) {
        Signature one = f;
        one.params.assign(1, f.params[k]);
        if (bindsAsItIs(one, std::vector<const Type *>(1, argTypes[k]), false, true)) continue;
        const Type *p = f.params[k], *given = (argTypes[k]->isReference() ? argTypes[k]->referent() : argTypes[k])->unqualified();
        const std::string of = given->isStructOrUnion() ? "class" : given->isScalar() ? "scalar" : "other";
        const std::string arg = (argTypes[k]->isReference() ? "an lvalue " : "a prvalue ") + of;
        if (!p->isReference()) return arg + " by value" + (given->isStructOrUnion() && argTypes[k]->isReference() ? " (not trivially copied)" : "");
        if (p->referent()->unqualified() != given) return arg + " bound by a reference to another type";
        return arg + (p->isRValueReference() ? " bound by `&&`" : p->referent()->isConst() ? " bound by `const &`" : " bound by `&`");
    }
    return "no parameter";
}

// A dependent-name call by its bare name of a member template of the ordinary class whose member template's body is made:
// `this->f(...)`, as Parser::memberTemplateCall reads it ([temp.dep]/1), where no ordinary member of the name stands beside it.
const std::vector<TemplateDecl> *Templates::ownMemberTemplates(syntax::NodeId call) const {
    const syntax::Tree &st = p_.syntaxTree_;
    if (bodyOwner_ == nullptr || st.node(call).kind != syntax::Kind::Call || st.node(call).count == 0) return nullptr;
    const syntax::NodeId callee = st.child(call, 0);
    const std::string name = st.text(callee);
    if (st.node(callee).kind != syntax::Kind::Name || (st.node(callee).marks & syntax::DependentName) == 0 || name.find_first_of(":<~ ") != std::string::npos)
        return nullptr;
    const std::map<std::string, std::vector<TemplateDecl> >::const_iterator m = memberTemplates_.find(bodyOwner_->tag() + "::" + name);
    if (m == memberTemplates_.end() || m->second.empty()) return nullptr;
    const Type *ordinary = p_.lookup_.findMemberOwner(bodyOwner_, name);
    if (ordinary != nullptr && ordinary->unqualified() != bodyOwner_) return nullptr;
    if (const std::vector<std::size_t> *set = p_.lookup_.overloadsOf(bodyOwner_->tag() + "::" + name))
        for (std::size_t k = 0; k < set->size(); k++)
            if (!p_.lookup_.functions_[(*set)[k]].fromTemplate) return nullptr;
    return &m->second;
}

// Its specialization as the replay's memberTemplateCall forms it: the one template the arguments deduce, instantiated, `this` the
// made body's own (a static body's none); void or scalar returns over scalars or references bound as they are.
std::string Templates::ownMemberTemplateCall(const std::vector<TemplateDecl> &set, syntax::NodeId call, const Substituted &s,
                                             const std::map<std::uint32_t, std::size_t> &calls, std::size_t *chosen, const Type **full) {
    const syntax::Tree &st = p_.syntaxTree_;
    std::vector<const Type *> argTypes;
    const std::string why = callArgTypes(call, s, &calls, &argTypes);
    if (!why.empty()) return "an own member template's call: " + why;
    std::size_t fit = set.size();
    std::vector<const Type *> binding;
    std::vector<long long> values;
    Packs packs;
    for (std::size_t t = 0; t < set.size(); t++) {
        std::vector<const Type *> b;
        std::vector<long long> v;
        Packs k;
        std::string no;
        if (!set[t].classParams.empty() || !set[t].classBinding.empty()) return "an own member template of a class with a binding";
        if (!deduceTemplateArguments(set[t], argTypes, &b, &v, &k, &no)) continue;
        if (fit != set.size()) return "an own member template's call two templates deduce";
        fit = t, binding = b, values = v, packs = k;
    }
    if (fit == set.size()) return "an own member template's call no template deduces";
    const TemplateDecl &mt = set[fit];
    for (std::size_t i = 0; i < mt.params.size(); i++)
        if (mt.params[i].isPack || i >= binding.size() || binding[i] == nullptr || p_.dependentType(binding[i]))
            return "an own member template's call over a pack or a parameter left unbound";
    const Type *wasOwner = bodyOwner_, *wasRead = readReturns_, *wasBody = bodyReturns_;
    const int wasThis = bodyThis_;
    const Signature *made = instantiateMemberTemplate(mt, binding, values, argumentsFromBinding(mt.params, binding, values, packs),
                                                      st.node(st.child(call, 0)).loc);
    bodyOwner_ = wasOwner, readReturns_ = wasRead, bodyReturns_ = wasBody, bodyThis_ = wasThis;
    if (made == nullptr) return "an own member template's call the instantiation answers with nothing";
    const std::size_t at = static_cast<std::size_t>(made - &p_.lookup_.functions_[0]);
    const Signature f = *made;
    if (f.variadic || f.params.size() != argTypes.size() || f.refThis != RefQual::None) return "an own member template's call by a default, an ellipsis or a ref-qualifier";
    if (!f.isStaticMember && (bodyThis_ < 0 || (bodyThis_ == 1 && !f.constThis))) return "an own member template's call needing a `this` the body has not";
    if (!(f.returns->isVoid() || f.returns->isScalar())) return "an own member template's call returning a class or a reference";
    for (std::size_t q = 0; q < f.params.size(); q++)
        if (!f.params[q]->isScalar() && !f.params[q]->isReference()) return "an own member template's call over a class by value";
    if (!bindsAsItIs(f, argTypes)) return "an own member template's call over a reference that binds no lvalue of its type as it is";
    if (!f.used) p_.noteUsed(at);
    *chosen = at;
    if (f.isStaticMember) return std::string();
    std::vector<const Type *> params(1, p_.types_.pointerTo(f.constThis ? p_.types_.withConst(wasOwner) : wasOwner));
    params.insert(params.end(), f.params.begin(), f.params.end());
    *full = p_.types_.functionType(f.returns, params, false);
    return std::string();
}

// The specialization a deduced call asks for, requested where and as the replay's call door does (instantiateViableTemplates
// in the instantiation's context), then ranked with the other candidates of the door's index (Overload::bestViable).
std::string Templates::requestCall(const Specialization sp, syntax::NodeId call, const Substituted &s,
                                   const std::map<std::uint32_t, std::size_t> &calls, std::size_t *chosen) {
    const syntax::Tree &st = p_.syntaxTree_;
    const bool binary = st.node(call).kind == syntax::Kind::Binary;     // R5-d: an operator a template deduces for (boundOperator)
    const std::string spelled = binary ? "operator" + st.text(call) : st.text(st.child(call, 0));
    const std::string written = binary ? spelled : spelled.substr(0, spelled.find('<'));
    std::vector<const Type *> explicitTypes;
    std::vector<std::string> made;
    if (written != spelled) {
        const std::string why = explicitUnder(call, s, &explicitTypes);
        if (!why.empty()) return why;
    }
    const bool listed = written != spelled;
    const std::string::size_type cut = written.rfind("::");
    const std::string name = cut == std::string::npos ? written : written.substr(cut + 2);
    std::string scope = cut == std::string::npos ? std::string() : written.substr(0, cut), named;
    if (scope.compare(0, 2, "::") == 0) scope.erase(0, 2);
    if (!binary && cut == std::string::npos && functionHidesTemplates(name)) return "a call an ordinary function hides the templates of";
    std::vector<const Type *> argTypes;
    bool prvalue = false, leftPrvalue = false;     // `a.base() != b.base()`: two prvalues of one class (prvaluePair)
    std::string why = binary ? operatorOperands(call, s, classBoundIn(s.to), &argTypes, &prvalue, &leftPrvalue) : callArgTypes(call, s, &calls, &argTypes);
    if (!binary && !why.empty() && why != DeducedCall && (argTypes.clear(), fixedArguments(call, &argTypes))) why.clear();
    if (prvalue != leftPrvalue) return "a deduced operator over a class's object and a prvalue of its class";
    if (!why.empty()) return why;
    const std::map<std::string, TemplateDecl>::const_iterator outer = templates_.find(sp.name);     // none: an ordinary class's, its own
    std::vector<Shadow> undo;
    bindTemplateParameters(sp.params, sp.binding, sp.values, sp.packs, &undo);
    const std::vector<std::string> wasStack = p_.namespaceStack_;
    if (outer != templates_.end() && !outer->second.ns.empty()) p_.namespaceStack_ = Parser::namespacePathStack(outer->second.ns);
    const std::string wasKey = p_.instantiationKey_, wasOf = p_.instantiationOf_, wasDisplay = p_.instantiationDisplay_;
    const int wasDepth = p_.instantiationDepth_;
    const bool wasInline = p_.replayingInline_;
    p_.instantiationKey_ = sp.isClass ? std::string() : sp.key, p_.instantiationOf_ = sp.isClass ? std::string() : sp.name;
    p_.instantiationDisplay_ = sp.isClass ? std::string() : sp.display;     // a class's member body replays with none (instantiatePending)
    p_.instantiationDepth_ = sp.depth, p_.replayingInline_ = true;
    std::vector<const Type *> given;
    for (std::size_t q = 0; q < argTypes.size(); q++) given.push_back(argTypes[q]->isReference() ? argTypes[q]->referent() : argTypes[q]);
    const std::vector<std::size_t> *set = nullptr;
    std::vector<std::size_t> merged;
    std::string chose;
    bool member = false;
    const bool wasRequesting = requesting_;
    requesting_ = true;     // each trial counted here, once (trialAgain)
    if (binary) {     // Overload::resolveOperator's instantiation, then its ranking (operatorChosen), where the replay's door asks them
        instantiateViableTemplates(operatorTemplates(name, given), argTypes, st.node(call).loc);
        requesting_ = wasRequesting;
        chose = operatorChosen(name, given[0], given[1], true, chosen, &member, prvalue, leftPrvalue);
    } else {
        const std::vector<TemplateDecl> reached = templatesNamed(name, scope, &named);
        instantiateViableTemplates(reached, argTypes, st.node(st.child(call, 0)).loc, listed ? &explicitTypes : nullptr, listed ? &made : nullptr);
        requesting_ = wasRequesting;
        const std::string key = p_.templateCallKey(name, named, templates_[name]);
        // [temp.arg.explicit]: the written list picks among the specializations it made, not the name's whole set.
        for (std::size_t m = 0; listed && m < made.size(); m++)
            for (std::size_t i = p_.lookup_.functions_.size(); i-- > 0;)
                if (p_.lookup_.functions_[i].symbol == made[m]) { merged.push_back(i); break; }
        // The door's set as its resolveOverload looks it up there: the key's, the unnamed namespace's and ADL's ([basic.lookup.argdep]).
        const std::string looked = p_.overload_.lookupName(key, given, nullptr);
        const std::string unqualified = cut == std::string::npos ? name : std::string();
        if (listed) set = merged.empty() ? nullptr : &merged;
        else set = memberTemplates_.count(looked) != 0 ? nullptr : p_.overload_.candidateSet(looked, key, given, nullptr, &merged, unqualified);
    }
    p_.namespaceStack_ = wasStack, p_.replayingInline_ = wasInline;
    p_.instantiationKey_ = wasKey, p_.instantiationOf_ = wasOf, p_.instantiationDisplay_ = wasDisplay, p_.instantiationDepth_ = wasDepth;
    unbindTemplateParameters(undo);
    if (binary) return chose;
    if (set == nullptr) return "a deduced call whose specialization was not made, which the replay refuses";
    std::size_t best = 0;
    const std::string ranked = rankedBest(*set, argTypes, "a deduced call", &best);
    if (!ranked.empty()) return ranked;
    const Signature &f = p_.lookup_.functions_[best];
    // A reference returned is to a scalar (the call an lvalue or an xvalue), or `std::move(x)`'s and `std::forward<A>(x)`'s C (one
    // `C &`, `C &&` or `C &` returned: an xvalue or an lvalue of the class); a reference parameter binds the lvalue - a class's by
    // `&` alone - directly ([dcl.init.ref]/5: the same type, so no temporary), its address passed as the replay's call does.
    const Type *ret = f.returns->isReference() ? f.returns->referent() : f.returns;
    const bool moved = f.returns->isReference() && ret->unqualified()->isStructOrUnion() && f.params.size() == 1 &&
                       f.params[0]->isReference() && !f.params[0]->isRValueReference() && f.params[0]->referent() == ret;
    const bool temporary = !f.returns->isReference() && ret->isStructOrUnion() && ret->isComplete() && ret->kind() != Kind::Union && !ret->hasDestructor();
    bool scalars = f.owner.empty() && !f.deleted && p_.overload_.leastArguments(f) == f.params.size() &&
                   (f.returns->isVoid() || ret->isScalar() || moved || temporary || (scalarArray(ret->unqualified()) && f.returns->isReference() && !f.returns->isRValueReference()));
    bool fixed = true;     // no dependent part: the read laid the temporary a scalar prvalue binds (`&r`), as the replay does
    for (std::uint32_t c = 1; c < st.node(call).count; c++) fixed = fixed && (st.node(st.child(call, c)).marks & (syntax::TypeDependent | syntax::DependentName)) == 0;
    if (!scalars || !bindsAsItIs(f, argTypes, fixed, true)) {
        if (checkBodies_)
            splitCensus_[(!f.owner.empty() ? std::string("a member") : f.deleted ? std::string("deleted")
                          : p_.overload_.leastArguments(f) != f.params.size() ? std::string("a default")
                          : !(f.returns->isVoid() || ret->isScalar() || moved) ? std::string("returns a class") : unboundShape(f, argTypes)) +
                         " @ " + p_.src_.where(st.node(call).loc)]++;
        return "a deduced call of a function over a class, a default, or a reference that binds no local as it is";
    }
    *chosen = best;
    return std::string();
}

static bool derivesFromClass(const Type *cls, const Type *want);

// Overload::bestViable over `set` for the bound argument types (an lvalue as a reference): a class candidate is ranked with the
// rest - a non-const `C &` binds no temporary ([dcl.init.ref]/5), so a scalar reaches it by no converting constructor, nor does a
// `C` its own class; any other asks one, which the read does not. `what` names the call in the reason.
std::string Templates::rankedBest(const std::vector<std::size_t> &set, const std::vector<const Type *> &argTypes, const std::string &what,
                                  std::size_t *chosen, const Ranking &how) {
    std::vector<const Type *> given;
    for (std::size_t q = 0; q < argTypes.size(); q++) given.push_back(argTypes[q]->isReference() ? argTypes[q]->referent() : argTypes[q]);
    std::vector<std::size_t> viable;
    std::vector<std::vector<Rank> > ranks;
    std::vector<bool> built;     // a viable candidate one of whose arguments a converting constructor makes
    for (std::size_t k = 0; k < set.size(); k++) {
        const Signature &f = p_.lookup_.functions_[set[k]];
        if (f.variadic || (how.defaults ? f.params.size() < given.size() || p_.overload_.leastArguments(f) > given.size() : f.params.size() != given.size()))
            continue;
        bool unviable = false;
        for (std::size_t q = 0; q < given.size(); q++) {
            const Type *c = (f.params[q]->isReference() ? f.params[q]->referent() : f.params[q])->unqualified();
            if (!c->isStructOrUnion() || c == given[q]->unqualified() ||
                (f.params[q]->isReference() && !f.params[q]->isRValueReference() && !f.params[q]->referent()->isConst()))
                continue;
            if (given[q]->unqualified()->isStructOrUnion() && noConversion(given[q], c)) { unviable = true; break; }
            // `insert(value_type(a, b))` beside `insert(const pair<K, V> &)`: reached by a constructor alone, its templates made in a door's walk
            if (given[q]->unqualified()->isStructOrUnion() &&
                (derivesFromClass(given[q], c) || (!noOneArgumentTemplate(c) && returnsConverted_ == nullptr) || !noConversionFunction(given[q], c)))
                return what + " beside a candidate over a class that takes a temporary, whose converting constructors the read does not ask";
            if (given[q]->unqualified()->isStructOrUnion()) continue;
            if (!noOneArgumentTemplate(c, true))
                return what + " beside a candidate over a class that takes a temporary of a scalar, whose constructor templates the read does not ask";
        }
        if (unviable) continue;     // lock_guard's deleted copy over a mutex: no conversion sequence ([over.match.viable]/3)
        std::vector<Rank> rank;
        bool constructs = false;
        for (std::size_t q = 0; q < given.size() && (rank.empty() || rank.back() != Rank::None); q++) {
            RankedArgument a;
            a.type = given[q]->id();
            a.lvalue = argTypes[q]->isReference();
            a.nullConstant = how.nulls != nullptr && (*how.nulls)[q];     // [conv.ptr]/1, as isNullConstant reads the replay's
            a.constructs = AskedConstructs(this, given[q], a, false, &constructs);
            rank.push_back(p_.overload_.rankArgument(a, f.params[q]));
        }
        if (rank.empty() || rank.back() != Rank::None) viable.push_back(set[k]), ranks.push_back(rank), built.push_back(constructs);
    }
    const int best = viable.empty() ? -1 : p_.overload_.bestViable(viable, ranks, given, false);
    if (best < 0) return what + " with no best candidate, which the replay refuses";
    // A loser a converting constructor reaches, beside a winner that needs none, makes no temporary, nor beside a local's constructor
    // (losersBuilt); but a member over its own class (string:394's `compare(s)`, :305's `insert(n, s)`) is laid a slot: ownLoserClass_.
    ownLoserClass_ = nullptr;
    for (std::size_t k = 0; k < built.size(); k++) {
        const bool loser = static_cast<int>(k) != best, loses = loser && !built[static_cast<std::size_t>(best)];
        if (!built[k] || (loser && how.losersBuilt) || (!loser && how.builtWinner) || (loses && (copiesOwnClass(viable[k]) || !takesOwnClass(viable[k], given)))) continue;
        const Type *own = nullptr;
        if (loses && how.ownLoser && ownLoserClass_ == nullptr && takesOwnClass(viable[k], given, &own) == 1) {
            // the slot the replay lays while its converting constructor's templates are tried (string's `(It, It)`); none, none
            if (memberTemplates_.count(Parser::constructorKey(own->tag())) != 0) ownLoserClass_ = own;
            continue;
        }
        return what + " beside a candidate a converting constructor makes viable, whose slot the replay lays apart";
    }
    *chosen = viable[static_cast<std::size_t>(best)];
    return std::string();
}

// A copy or move constructor of its own class (one parameter, a reference to that class): a scalar reaches it by a converting
// constructor alone, so where another candidate wins without one, it loses and no temporary is made for it ([over.match.best]).
bool Templates::copiesOwnClass(std::size_t fn) const {
    const Signature &f = p_.lookup_.functions_[fn];
    if (f.params.size() != 1 || !f.params[0]->isReference()) return false;
    const Type *c = f.params[0]->referent()->unqualified();
    const std::vector<std::size_t> *own = c->isStructOrUnion() ? p_.lookup_.overloadsOf(Parser::constructorKey(c->tag())) : nullptr;
    return own != nullptr && std::find(own->begin(), own->end(), fn) != own->end();
}

// How many parameters of a member are its own class (by value or reference) where the argument is not of that class; `own` that class.
int Templates::takesOwnClass(std::size_t fn, const std::vector<const Type *> &given, const Type **own) const {
    const Signature &f = p_.lookup_.functions_[fn];
    int n = 0;
    for (std::size_t q = 0; !f.owner.empty() && q < f.params.size() && q < given.size(); q++) {
        const Type *c = (f.params[q]->isReference() ? f.params[q]->referent() : f.params[q])->unqualified();
        if (c->isStructOrUnion() && c->tag() == f.owner && c != given[q]->unqualified()) {
            n++;
            if (own != nullptr) *own = c;
        }
    }
    return n;
}

// No constructor template of `c` takes one argument: each has two parameters or more, no default, no pack (patternPlain), so the
// replay's instantiateConstructorTemplates for one argument makes none of them.
bool Templates::noOneArgumentTemplate(const Type *c, bool scalar) const {
    const std::map<std::string, std::vector<TemplateDecl> >::const_iterator it = memberTemplates_.find(Parser::constructorKey(c->tag()));
    for (std::size_t t = 0; it != memberTemplates_.end() && t < it->second.size(); t++) {
        const TemplateDecl &mt = it->second[t];
        bool pack = false;
        for (std::size_t k = 0; k < mt.params.size(); k++) pack = pack || mt.params[k].isPack;
        if (pack || mt.pattern == nullptr || !mt.patternPlain || mt.pattern->isVariadicFn()) return false;
        const Type *first = mt.pattern->params().empty() ? nullptr : mt.pattern->params()[0];
        if (first != nullptr && first->isReference()) first = first->referent();
        // [temp.deduct.call]/4: a class template-id parameter deduces from a class argument alone, never from a scalar.
        if (scalar && first != nullptr && first->unqualified()->isStructOrUnion()) continue;
        if (scalar && mt.isExplicit) continue;     // [over.match.copy]/1.1: an explicit one converts no scalar a parameter is copy-initialised from
        if (mt.pattern->params().size() < 2) return false;
    }
    return true;
}


// [over.best.ics]: g is no class derived from c, c has no constructor template of one argument and no non-explicit constructor of one
// argument but its copy or move, and neither g nor a base of g has a conversion function - so no sequence reaches a `c` from a `g`.
bool Templates::noConversion(const Type *g, const Type *c) const {
    g = g->unqualified(), c = c->unqualified();
    const std::vector<std::size_t> *set = p_.lookup_.overloadsOf(Parser::constructorKey(c->tag()));
    if ((set == nullptr && !c->isComplete()) || derivesFromClass(g, c) || !noOneArgumentTemplate(c)) return false;
    for (std::size_t k = 0; set != nullptr && k < set->size(); k++) {     // none declared: its implicit copy and move alone
        const Signature &f = p_.lookup_.functions_[(*set)[k]];
        if (f.isExplicit || f.params.empty() || p_.overload_.leastArguments(f) > 1) continue;
        if ((f.params[0]->isReference() ? f.params[0]->referent() : f.params[0])->unqualified() != c) return false;
    }
    return noConversionFunction(g, c);
}

// Neither g nor a base of g has a conversion function, nor one of its templates, that gives c or a class derived from c.
bool Templates::noConversionFunction(const Type *g, const Type *c) const {
    g = g->unqualified(), c = c->unqualified();
    std::set<std::string> tags;
    for (std::vector<const Type *> work(1, g); !work.empty(); ) {
        const Type *t = work.back()->unqualified();
        work.pop_back();
        tags.insert(t->tag());
        for (std::size_t i = 0; i < t->bases().size(); i++) work.push_back(t->bases()[i].type);
    }
    // A conversion function counts only if it gives c or a class derived from it (a lambda's to a function pointer gives neither).
    for (std::size_t k = 0; k < p_.lookup_.functions_.size(); k++) {
        const Signature &f = p_.lookup_.functions_[k];
        if (!Parser::isConversionName(f.name) || tags.count(f.owner) == 0) continue;
        const Type *r = (f.returns->isReference() ? f.returns->referent() : f.returns)->unqualified();
        if (r->isStructOrUnion() && (r == c || derivesFromClass(r, c))) return false;
    }
    for (std::map<std::string, std::vector<TemplateDecl> >::const_iterator it = memberTemplates_.begin(); it != memberTemplates_.end(); ++it) {
        const std::string::size_type at = it->first.rfind("::");
        if (at != std::string::npos && tags.count(it->first.substr(0, at)) != 0 && Parser::isConversionName(it->first.substr(at + 2))) return false;
    }
    return true;
}

Templates::AskedConstructs::AskedConstructs(Templates *t, const Type *given, const RankedArgument &a, bool always, bool *seen)
    : t(t), given(given), type(a.type), lvalue(a.lvalue), nullConstant(a.nullConstant), always(always), seen(seen) {}

bool Templates::AskedConstructs::operator()(const Type *to) const {
    if (given->unqualified()->isStructOrUnion() && (always || t->returnsConverted_ != nullptr))
        t->instantiateConstructorTemplates(to->unqualified(), std::vector<const Type *>(1, given), 0);
    RankedArgument bare;
    bare.type = type, bare.lvalue = lvalue, bare.nullConstant = nullConstant;
    const bool r = t->readConstructs(to, bare);
    if (seen != nullptr) *seen = *seen || r;
    return r;
}

// Parser::convertingConstructor for a scalar argument, its constructor templates none that takes one: the non-explicit constructor, not the
// copy, that takes one argument and ranks it best ([over.ics.user]); none or two alike answer no.
bool Templates::readConstructs(const Type *plain, const RankedArgument &a) {
    plain = plain->unqualified();
    const std::vector<std::size_t> *set = plain->isStructOrUnion() ? p_.lookup_.overloadsOf(Parser::constructorKey(plain->tag())) : nullptr;
    if (set == nullptr) return false;
    const Signature *found = nullptr;
    Rank foundRank = Rank::None;
    bool ambiguous = false;
    for (std::size_t k = 0; k < set->size(); k++) {
        const Signature &c = p_.lookup_.functions_[(*set)[k]];
        if (c.isExplicit || c.params.empty() || p_.overload_.leastArguments(c) > 1) continue;
        const Type *bare = (c.params[0]->isReference() ? c.params[0]->referent() : c.params[0])->unqualified();
        if (bare == plain) continue;
        const Rank r = p_.overload_.rankArgument(a, c.params[0]);
        if (r == Rank::None) continue;
        if (found == nullptr) { found = &c; foundRank = r; continue; }
        const std::vector<Rank> x(1, r), y(1, foundRank);
        if (p_.overload_.betterCandidate(x, y, c, *found, false, false)) found = &c, foundRank = r, ambiguous = false;
        else if (!p_.overload_.betterCandidate(y, x, *found, c, false, false)) ambiguous = true;
    }
    return found != nullptr && !ambiguous;
}

// [temp.dep.candidate] for a qualified callee: the ordinary functions its lookup found at the definition, no ADL added, ranked over
// the bound argument types (rankedBest); one of scalars or of references bound as they are (bindsAsItIs), as requestCall's.
std::string Templates::qualifiedCall(syntax::NodeId call, const Substituted &s, const std::map<std::uint32_t, std::size_t> &calls,
                                     std::size_t *chosen) {
    const Parser::QualifiedFound &q = p_.qualifiedFound_.at(p_.syntaxTree_.child(call, 0).v);
    if (q.functions.empty()) return "a qualified call whose name finds no function at the definition, which the replay resolves";
    for (std::size_t k = 0; k < q.functions.size(); k++) {
        const Signature &g = p_.lookup_.functions_[q.functions[k]];
        if (g.fromTemplate || (!g.owner.empty() && (!g.isStaticMember || g.access != Access::Public)))     // a public static member: no `this`
            return "a qualified call whose name finds a member or a specialization, which the replay resolves";
    }
    std::vector<const Type *> argTypes;
    const std::string why = callArgTypes(call, s, &calls, &argTypes);
    if (!why.empty()) return "a qualified call: " + why;
    std::size_t best = 0;
    const std::string ranked = rankedBest(q.functions, argTypes, "a qualified call", &best);
    if (!ranked.empty()) return ranked;
    const Signature &f = p_.lookup_.functions_[best];
    const Type *ret = f.returns->isReference() ? f.returns->referent() : f.returns;
    const Type *cls = f.returns->isReference() ? nullptr : ret->unqualified();     // `TypeTable::id(r.type)`: the call's temporary
    const Signature *d = cls != nullptr && cls->isStructOrUnion() ? p_.destructorOf(cls) : nullptr;
    const bool byValue = cls != nullptr && cls->kind() == Kind::Struct && cls->isComplete() && !p_.dependentType(cls) &&
                         (d == nullptr || (d->access == Access::Public && !d->deleted));
    if (f.deleted || f.variadic || p_.overload_.leastArguments(f) != f.params.size() || !(f.returns->isVoid() || ret->isScalar() || byValue) ||
        !bindsAsItIs(f, argTypes))
        return "a qualified call of a function over a class, a default, or a reference that binds no local as it is";
    if (d != nullptr && !d->used) p_.noteUsed(static_cast<std::size_t>(d - &p_.lookup_.functions_[0]));
    *chosen = best;
    return std::string();
}

// [temp.dep.candidate] where the definition found nothing: ADL's set at the instantiation, the keys the replay's definitionAndAdl
// keeps (Overload::adlKeys) - each also one its candidateSet asks - ranked by rankedBest; a function template's name deduces.
std::string Templates::adlOnlyCall(syntax::NodeId call, const Substituted &s, const std::map<std::uint32_t, std::size_t> &calls,
                                   std::size_t *chosen) {
    const std::string written = p_.syntaxTree_.text(p_.syntaxTree_.child(call, 0));
    if (fnTemplates_.count(written) != 0) return templateCandidates(call, s, &calls);
    std::vector<const Type *> argTypes, given;
    const std::string why = callArgTypes(call, s, &calls, &argTypes);
    if (!why.empty()) return "an ADL-only call: " + why;
    for (std::size_t q = 0; q < argTypes.size(); q++) given.push_back(argTypes[q]->isReference() ? argTypes[q]->referent() : argTypes[q]);
    const std::vector<std::string> keys = p_.overload_.adlKeys(written, given), prefixes = p_.lookup_.associatedPrefixes(given, false);
    std::vector<std::size_t> set;
    for (std::size_t k = 0; k < keys.size(); k++) {
        const std::vector<std::size_t> *found = p_.lookup_.overloadsOf(keys[k]);
        if (found == nullptr) continue;
        bool asked = keys[k] == written;
        for (std::size_t q = 0; q < prefixes.size() && !asked; q++) asked = prefixes[q] + written == keys[k];
        if (!asked) return "an ADL-only call whose argument's namespace the replay's candidate set does not ask (a nested class's)";
        for (std::size_t q = 0; q < found->size(); q++) {
            const Signature &f = p_.lookup_.functions_[(*found)[q]];
            if (f.fromTemplate || !f.owner.empty()) return "an ADL-only call reaching a member or a specialization, which the replay resolves";
            if (std::find(set.begin(), set.end(), (*found)[q]) == set.end()) set.push_back((*found)[q]);
        }
    }
    const Type *own = s.to.empty() ? nullptr : s.to.back();     // a member door's own class stands last (readStands)
    own = own != nullptr && own->isReference() ? own->referent()->unqualified() : own != nullptr ? own->unqualified() : nullptr;
    if (set.empty() && own != nullptr && own->isStructOrUnion() && p_.lookup_.overloadsOf(own->tag() + "::" + written) != nullptr)
        return "an ADL-only call naming a member of the bound class, which the read did not record as one";
    if (set.empty()) return "an ADL-only call ADL answers with nothing, which the replay refuses as clang does";
    std::size_t best = 0;
    const std::string ranked = rankedBest(set, argTypes, "an ADL-only call", &best);
    if (!ranked.empty()) return ranked;
    const Signature &f = p_.lookup_.functions_[best];
    const Type *ret = f.returns->isReference() ? f.returns->referent() : f.returns;
    const Type *cls = f.returns->isReference() ? nullptr : ret->unqualified();     // `controlOf(e.ins)`: the call's temporary (R5-f)
    const Signature *d = cls != nullptr && cls->isStructOrUnion() ? p_.destructorOf(cls) : nullptr;
    const bool byValue = cls != nullptr && cls->kind() == Kind::Struct && cls->isComplete() && !p_.dependentType(cls) &&
                         (d == nullptr || (d->access == Access::Public && !d->deleted));
    if (f.deleted || f.variadic || p_.overload_.leastArguments(f) != f.params.size() || !(f.returns->isVoid() || ret->isScalar() || byValue) ||
        !bindsAsItIs(f, argTypes))
        return "an ADL-only call of a function over a class, a default, or a reference that binds no local as it is";
    if (d != nullptr && !d->used) p_.noteUsed(static_cast<std::size_t>(d - &p_.lookup_.functions_[0]));
    *chosen = best;
    return std::string();
}

// [basic.lookup.argdep]/2: a pointer to a class adds its namespaces' functions of the name to the definition's `found` - empty
// where every associated namespace is the global one and each of its functions of the name is in `found`; else why not.
std::string Templates::adlAdds(const std::string &written, const std::vector<const Type *> &given, const std::vector<std::size_t> &found) const {
    if (fnTemplates_.count(written) != 0) return "a dependent-name call over a pointer to a class, its name a function template's too";
    const std::vector<std::string> keys = p_.overload_.adlKeys(written, given);
    for (std::size_t k = 0; k < keys.size(); k++) {
        const std::vector<std::size_t> *more = p_.lookup_.overloadsOf(keys[k]);
        if (keys[k] != written) return "a dependent-name call over a pointer to a class of a namespace other than the global one";
        for (std::size_t q = 0; more != nullptr && q < more->size(); q++) {
            bool known = false;
            for (std::size_t f = 0; f < found.size() && !known; f++) known = p_.lookup_.functions_[found[f]].symbol == p_.lookup_.functions_[(*more)[q]].symbol;
            if (!known) return "a dependent-name call over a pointer to a class whose namespace ADL adds a function of the name to";
        }
    }
    return std::string();
}

// [temp.dep.type]: `order::less(x)` or `KeyOf::get(x)`, a scope the read waited for (Parser::scopedCallees_) made under the binding;
// its static members of the name ranked over the bound argument types (rankedBest), a reference returned an lvalue (R5-c).
std::string Templates::scopedCall(syntax::NodeId call, const Substituted &s, const std::map<std::uint32_t, std::size_t> &calls,
                                  std::size_t *chosen) {
    const std::pair<const Type *, std::string> &w = p_.scopedCallees_.at(p_.syntaxTree_.child(call, 0).v);
    const Type *cls = w.first != nullptr ? need(s, w.first).type : nullptr;
    cls = cls == nullptr ? nullptr : (cls->isReference() ? cls->referent() : cls)->unqualified();
    if (cls == nullptr || !cls->isStructOrUnion() || p_.dependentType(cls) || !cls->isComplete())
        return "a static call through a scope the binding makes no complete class of";
    const std::vector<std::size_t> *set = p_.lookup_.overloadsOf(cls->tag() + "::" + w.second);
    if (set == nullptr) return "a static call through a scope the binding makes, whose class declares no function of the name";
    for (std::size_t k = 0; k < set->size(); k++)
        if (!p_.lookup_.functions_[(*set)[k]].isStaticMember) return "a call through a scope the binding makes of a member other than static";
    std::vector<const Type *> argTypes;
    const std::string why = callArgTypes(call, s, &calls, &argTypes);
    if (!why.empty()) return "a static call through a scope the binding makes: " + why;
    std::size_t best = 0;
    const std::string ranked = rankedBest(*set, argTypes, "a static call through a scope the binding makes", &best);
    if (!ranked.empty()) return ranked;
    const Signature &f = p_.lookup_.functions_[best];
    if (f.deleted || f.variadic || f.access != Access::Public || p_.overload_.leastArguments(f) != f.params.size() ||
        f.returns->isRValueReference() || !(f.returns->isVoid() || f.returns->isScalar() || f.returns->isReference()) || !bindsAsItIs(f, argTypes))
        return "a static call through a scope the binding makes of a function not public, over a default or a class by value, or returning a class";
    *chosen = best;
    return std::string();
}

// `C<T>::f` named, not called: the one static member function of the name in the class the binding makes, or npos where the
// class declares no function of it (a static data member, which the caller refuses).
std::string Templates::scopedAddress(const std::pair<const Type *, std::string> &scope, const Substituted &s, std::size_t *chosen) {
    const Type *cls = scope.first != nullptr ? need(s, scope.first).type : nullptr;
    cls = cls == nullptr ? nullptr : cls->unqualified();
    if (cls == nullptr || !cls->isStructOrUnion() || p_.dependentType(cls) || !cls->isComplete())
        return "a function named through a scope the binding makes no complete class of";
    const std::vector<std::size_t> *set = p_.lookup_.overloadsOf(cls->tag() + "::" + scope.second);
    if (set == nullptr) return std::string();
    if (set->size() != 1) return "an overloaded function named through a scope the binding makes, which the target type chooses";
    const Signature &f = p_.lookup_.functions_[set->front()];
    if (!f.isStaticMember || f.deleted || f.access != Access::Public)
        return "a function named through a scope the binding makes, other than a public static member";
    *chosen = set->front();
    return std::string();
}

// A literal 0 - the one null pointer constant isNullConstant takes from an integer.
bool Templates::zeroLiteral(const syntax::Tree &st, syntax::NodeId id) {
    std::string x = st.node(id).kind == syntax::Kind::IntLit ? st.text(id) : std::string();
    while (!x.empty() && std::string("uUlL").find(x.back()) != std::string::npos) x.pop_back();
    if (x.size() > 2 && x[0] == '0' && std::string("xXbB").find(x[1]) != std::string::npos) x.erase(0, 2);
    return !x.empty() && x.find_first_not_of('0') == std::string::npos;
}

const Type *Templates::pointerBesideNull(const syntax::Tree &st, syntax::NodeId cond, const Type *x, const Type *y) {
    if (x->isPointer() && (y->isNullPtr() || zeroLiteral(st, st.child(cond, 2)))) return x->unqualified();
    if (y->isPointer() && (x->isNullPtr() || zeroLiteral(st, st.child(cond, 1)))) return y->unqualified();
    return nullptr;
}

// Which of a call's arguments from `first` is a literal 0.
static std::vector<bool> zeroLiterals(const syntax::Tree &st, syntax::NodeId call, std::uint32_t first) {
    std::vector<bool> out;
    for (std::uint32_t c = first; c < st.node(call).count; c++) out.push_back(Templates::zeroLiteral(st, st.child(call, c)));
    return out;
}

// A class's name without its scope or template arguments: `std::function<bool (int)>` is `function`.
static std::string injectedName(const std::string &tag) {
    std::string::size_type end = tag.size();
    for (int depth = 0; end != 0 && tag[tag.size() - 1] == '>'; ) {
        end--;
        depth += tag[end] == '>' ? 1 : tag[end] == '<' ? -1 : 0;
        if (depth == 0) break;
    }
    const std::string name = tag.substr(0, end);
    const std::string::size_type cut = name.rfind("::");
    return cut == std::string::npos ? name : name.substr(cut + 2);
}

// R5-e: the type the bound class names `callee` by, a dependent-name callee the definition found nothing for, or null; R5-d
// step 7: or a type-dependent callee the read resolved to nothing, its arguments not dependent (`iterator(&head_, &head_)`).
const Type *Templates::memberTypeCalled(syntax::NodeId callee, const Substituted &s) {
    const syntax::Tree &st = p_.syntaxTree_;
    const auto held = callee.valid() ? p_.templateIdCallees_.find(callee.v) : p_.templateIdCallees_.end();
    if (held != p_.templateIdCallees_.end()) return need(s, held->second).type;     // R5 (m8r5e74): `pair<T1, T2>(a, b)`'s class
    const bool named = callee.valid() && ((st.node(callee).marks & syntax::DependentName) != 0 ||
                                          ((st.node(callee).marks & syntax::TypeDependent) != 0 && p_.resolutions_.count(callee.v) == 0));
    const auto r = callee.valid() && !named && st.node(callee).kind == syntax::Kind::Name ? p_.resolutions_.find(callee.v) : p_.resolutions_.end();
    if (r != p_.resolutions_.end() && r->second.what == Parser::Resolved::TypeName && r->second.type != nullptr && !p_.dependentType(r->second.type) &&
        !overRead(r->second.type) && r->second.type->isStructOrUnion() && r->second.type->isComplete())
        return r->second.type;     // `Live()` of a class no binding changes
    if (!named || st.node(callee).kind != syntax::Kind::Name ||
        st.text(callee).find_first_of(":<") != std::string::npos || s.to.empty() || s.to.back() == nullptr)
        return nullptr;
    const Type *own = s.to.back()->isReference() ? s.to.back()->referent() : s.to.back();     // a member door's own class (readStands)
    if (!own->unqualified()->isStructOrUnion()) return nullptr;
    // R5 (m8r5e15): the injected-class-name, `function(o)` in a member of function<R(Args...)> ([temp.local]/1): the class itself.
    if (st.text(callee) == injectedName(own->unqualified()->tag())) return own->unqualified();
    for (const std::string &f : st.foundSymbols(callee))     // a member typedef hides a namespace template the read found ([basic.lookup.unqual])
        if (!f.empty()) return nullptr;
    return p_.lookup_.findTypedef(own->unqualified()->tag() + "::" + st.text(callee));
}

// A temporary's ranking: a constructor template that deduces for the arguments (`const_iterator(at)` over `iterator`) made
// first, as the replay's call makes it, then ranked with the rest; only in a door's walk, as ownedLocal's.
Templates::Ranking Templates::convertingRanking(const Type *cls, const std::vector<const Type *> &argTypes, syntax::NodeId at,
                                                const std::vector<bool> &zeros) {
    const bool made = returnsConverted_ != nullptr && templateDeduces(Parser::constructorKey(cls->tag()), argTypes);
    if (made) instantiateConstructorTemplates(cls, argTypes, p_.syntaxTree_.node(at).loc);
    return Ranking::over(&zeros).withOwnLoser().withTemplatesMade(made);
}

// R5: a class whose `C()` is its zeroed bytes - no constructor, destructor, vptr or virtual base, no member a constructor builds -
// the parser's plain temporary (Lowering::plainTemporary).
bool Templates::plainTemporaryClass(const Type *cls) const {
    return cls->isStructOrUnion() && cls->kind() != Kind::Union && cls->isComplete() && !cls->polymorphic() && !cls->hasVirtualBase() &&
           !cls->hasDestructor() && !cls->nonTrivialCopy() && p_.lookup_.overloadsOf(Parser::constructorKey(cls->tag())) == nullptr &&
           !p_.constructedClass(cls) && !p_.needsConstruction(cls);
}

// [dcl.init.list]/3: an aggregate of scalar members, no base, each value of its member's own type - no conversion to narrow.
bool Templates::listedExactly(const Type *cls, const std::vector<const Type *> &argTypes) const {
    const std::vector<Member> &ms = cls->members();
    if (!cls->bases().empty() || argTypes.size() > ms.size()) return false;
    for (std::size_t i = 0; i < ms.size(); i++)
        if (!ms[i].type->isScalar() || ms[i].isBitField() || ms[i].anonUnion != nullptr || p_.memberInit_.count(cls->tag() + "::" + ms[i].name) != 0) return false;
    for (std::size_t i = 0; i < argTypes.size(); i++)
        if ((argTypes[i]->isReference() ? argTypes[i]->referent() : argTypes[i])->unqualified() != ms[i].type->unqualified()) return false;
    return true;
}

// [temp.nondep]: `A{a, b}` of an aggregate no binding changes, over arguments none of which is dependent, whose members the read
// built (Lowering::recordedTemporaryNode), a local class's as the instance's own, its destructor public and noted used.
bool Templates::readAggregate(syntax::NodeId call, const Type *cls, const Type *made) {
    const syntax::Tree &st = p_.syntaxTree_;
    for (std::uint32_t c = 0; c < st.node(call).count; c++)
        if ((st.node(st.child(call, c)).marks & (syntax::TypeDependent | syntax::DependentName)) != 0) return false;
    const auto r = p_.resolutions_.find(call.v);
    const auto t = p_.resolutions_.find(st.child(call, 0).v);
    const auto b = p_.listsAt_.find(st.node(call).loc);
    if (r == p_.resolutions_.end() || r->second.what != Parser::Resolved::Temporary || !r->second.symbol.empty() || r->second.type != cls ||
        t == p_.resolutions_.end() || t->second.what != Parser::Resolved::TypeName || t->second.type != cls || overRead(cls) || (Parser::underRead(cls->tag()) && made == cls) ||
        b == p_.listsAt_.end() || !b->second.members)
        return false;
    const Signature *d = p_.destructorOf(made);
    if (d == nullptr) return true;
    if (d->access != Access::Public || d->deleted) return false;
    if (!d->used) p_.noteUsed(static_cast<std::size_t>(d - &p_.lookup_.functions_[0]));     // the use the replay's temporary makes
    return true;
}

// R5-e: `T(args)` whose `T` the definition found nothing for and the bound class names as a member type: a class temporary
// ([temp.res]/3 has the read take it for a call), its constructor chosen as memberConstructor's, recorded as the call's function
// (Typer::boundCall makes the node the parser's Temporary). False where `T` is no such member type.
bool Templates::memberTypeTemporary(syntax::NodeId call, const Substituted &s, const std::map<std::uint32_t, std::size_t> &calls,
                                    std::size_t *chosen, std::string *why) {
    const syntax::Tree &st = p_.syntaxTree_;
    const Type *t = memberTypeCalled(st.node(call).count != 0 ? st.child(call, 0) : syntax::NodeId(), s);
    if (t == nullptr) return false;
    const Type *cls = t->unqualified();
    std::vector<const Type *> argTypes;
    std::vector<std::size_t> moved;
    const std::vector<bool> zeros = zeroLiterals(st, call, 1);
    const Signature *f = nullptr;
    const bool injected = st.text(st.child(call, 0)) == injectedName(cls->tag());
    const Type *own = readLocalMade(s, cls) ? need(s, cls).type : cls;     // a local class's, the instance's (localClassesMade)
    if (!cls->isStructOrUnion() || cls->kind() == Kind::Union || p_.dependentType(cls))
        *why = "a functional cast to a member type of the bound class that is no class";
    else if (fixedTemporary(call) != Parser::PendingBody::npos()) f = &p_.lookup_.functions_[fixedTemporary(call)];     // [temp.nondep]: the read's
    else if (st.node(call).count == 1 && plainsHeld_ != nullptr && plainTemporaryClass(cls)) {     // R5: `__sort_less<T>()`, zeroed
        (*plainsHeld_)[call.v] = (*plainsHeld_)[st.child(call, 0).v] = cls;
        *chosen = static_cast<std::size_t>(-1);
        return true;
    }
    else if (st.text(call) == "{}" && plainsHeld_ != nullptr && readAggregate(call, cls, own)) {     // `Pad{k, r.target}`
        (*plainsHeld_)[call.v] = (*plainsHeld_)[st.child(call, 0).v] = own;
        *chosen = static_cast<std::size_t>(-1);
        return true;
    }
    else if (!(*why = callArgTypes(call, s, &calls, &argTypes, 1, true, &moved)).empty()) *why = "a class temporary of a member type: " + *why;
    else if (st.text(call) == "{}" && plainsHeld_ != nullptr && plainTemporaryClass(cls) && listedExactly(cls, argTypes)) {     // `P{a, b}`
        (*plainsHeld_)[call.v] = (*plainsHeld_)[st.child(call, 0).v] = cls;
        *chosen = static_cast<std::size_t>(-1);
        return true;
    }
    else if (injected && (f = constCopy(cls, argTypes)) != nullptr) {}     // no template's trial: [over.match.best]/1.6
    else if ((*why = constructorFor(cls, argTypes, "a class temporary of a member type", &f, convertingRanking(cls, argTypes, call, zeros).withMoved(&moved))).empty() && f == nullptr)
        *why = "a class temporary of a member type copied as bytes";
    for (std::size_t q = 0; why->empty() && f != nullptr && q < moved.size(); q++) {     // `function(std::move(f))`: F's bytes alone
        const Type *pc = moved[q] < f->params.size() && !f->params[moved[q]]->isReference() ? f->params[moved[q]]->unqualified() : nullptr;
        if (pc != nullptr && (pc->nonTrivialCopy() || p_.destructorOf(pc) != nullptr))
            *why = "a class temporary of a member type over a class's xvalue by value, whose move the read records no copy of";
    }
    const Signature *d = why->empty() ? p_.destructorOf(cls) : nullptr;
    if (d != nullptr && !d->used && d->access == Access::Public && !d->deleted)     // the use the replay's temporary makes (m8r5e39: any)
        p_.noteUsed(static_cast<std::size_t>(d - &p_.lookup_.functions_[0]));
    if (d != nullptr && (!d->used || d->access != Access::Public || d->deleted))
        *why = "a class temporary of a member type whose destructor is not public or not used yet";
    if (why->empty()) *chosen = static_cast<std::size_t>(f - &p_.lookup_.functions_[0]);
    return true;
}

// R5: `C(e)`, `(C)e` or `static_cast<C>(e)` of one operand to a class under the binding: its class, or null.
const Type *Templates::classCastTarget(syntax::NodeId id, const Substituted &s) {
    if (p_.syntaxTree_.node(id).kind != syntax::Kind::Cast || p_.syntaxTree_.node(id).count != 1 || p_.refCastTypes_.count(id.v) != 0 ||
        p_.castTypes_.count(id.v) == 0)
        return nullptr;
    const Type *to = need(s, p_.castTypes_.at(id.v)).type;
    return to != nullptr && !p_.dependentType(to) && !to->isReference() && to->isStructOrUnion() ? to->unqualified() : nullptr;
}

// `C(d)`, `C x = d`, `c != d` of a prvalue d of another class D with no destructor: C's public non-explicit `C(const D &)`, its
// constructor templates made first as the replay's conversion makes them; only in a door's walk, as convertingRanking's.
std::string Templates::prvalueConverted(const Type *cls, const Type *from, syntax::NodeId at, const std::string &what, const Signature **f) {
    if (returnsConverted_ == nullptr || from->hasDestructor()) return what + ", which the lowering does not build";
    const std::vector<const Type *> one(1, from);
    instantiateConstructorTemplates(cls, one, p_.syntaxTree_.node(at).loc);
    const std::string why = constructorFor(cls, one, what, f, Ranking::over(nullptr).withTemplatesMade(true));
    if (!why.empty()) return why;
    if (*f == nullptr || (*f)->isExplicit || (*f)->params.size() != 1 || !(*f)->params[0]->isReference() || !(*f)->params[0]->referent()->isConst() ||
        (*f)->params[0]->referent()->unqualified() != from)
        return what + ", by a constructor other than a public `C(const D &)`";
    return std::string();
}

// R5: such a cast's temporary, built by the converting constructor constructorFor chooses for its operand (Typer::boundCall's Temporary).
std::string Templates::classCastTemporary(syntax::NodeId id, const Substituted &s, const std::map<std::uint32_t, std::size_t> &calls, std::size_t *chosen) {
    const Type *cls = classCastTarget(id, s);
    std::vector<const Type *> argTypes;
    std::vector<std::size_t> moved;
    const Signature *f = nullptr;
    std::string why;
    if (cls->kind() == Kind::Union || !cls->isComplete() || cls->polymorphic() || cls->hasVirtualBase())
        return "a cast to a union, a polymorphic class or one with a virtual base";
    syntax::NodeId a = p_.syntaxTree_.child(id, 0);
    while (p_.syntaxTree_.node(a).kind == syntax::Kind::Paren && p_.syntaxTree_.node(a).count == 1) a = p_.syntaxTree_.child(a, 0);
    const std::map<std::uint32_t, std::size_t>::const_iterator k = calls.find(a.v);
    const Type *r = k != calls.end() ? p_.lookup_.functions_[k->second].returns : nullptr;
    if (r != nullptr && !r->isReference() && r->unqualified()->isStructOrUnion() && r->unqualified() != cls) {     // `const_iterator(t_.insertNew(k))`
        if (!(why = prvalueConverted(cls, r->unqualified(), id, "a cast to a class from a prvalue of another class", &f)).empty()) return why;
    } else if (!(why = callArgTypes(id, s, &calls, &argTypes, 0, true, &moved)).empty()) {
        return "a cast to a class: " + why;
    } else if (!(why = constructorFor(cls, argTypes, "a cast to a class", &f, convertingRanking(cls, argTypes, id, zeroLiterals(p_.syntaxTree_, id, 0)).withMoved(&moved))).empty()) {
        return why;
    }
    const Type *own = f == nullptr && argTypes.size() == 1 ? (argTypes[0]->isReference() ? argTypes[0]->referent() : argTypes[0])->unqualified() : nullptr;
    if (own == cls && plainsHeld_ != nullptr && !cls->nonTrivialCopy() && !cls->hasDestructor()) {     // `C(c)`: c's bytes, a temporary no constructor builds
        (*plainsHeld_)[id.v] = cls;
        *chosen = static_cast<std::size_t>(-1);
        return std::string();
    }
    if (f == nullptr) return "a cast to a class copied as bytes";
    const Signature *d = p_.destructorOf(cls);
    if (d != nullptr && !d->used && d->access == Access::Public && !d->deleted) p_.noteUsed(static_cast<std::size_t>(d - &p_.lookup_.functions_[0]));
    if (d != nullptr && (!d->used || d->access != Access::Public || d->deleted)) return "a cast to a class whose destructor is not public or not used yet";
    *chosen = static_cast<std::size_t>(f - &p_.lookup_.functions_[0]);
    return std::string();
}

// R5-e: what keeps a local or parameter of class `cls`, which the read named over the parameters, from the made body; empty if none.
std::string Templates::ownedShape(syntax::NodeId var, const Type *cls, bool array, bool param) const {
    if (array) return "an array of them, whose vector helper the replay emits";
    if (cls->kind() == Kind::Union || p_.dependentType(cls) || !cls->isComplete()) return "a union, or a class the binding leaves incomplete";
    const Signature *d = p_.destructorOf(cls);
    if (d != nullptr && (d->access != Access::Public || d->deleted)) return "a class whose destructor is not public";
    if (param) return std::string();     // R5 (m8r5e80): Itanium's caller destroys it, Microsoft's callee as a local
    const std::unordered_map<std::uint32_t, int>::const_iterator form = p_.varForms_.find(var.v);
    if (form != p_.varForms_.end() && form->second >= 2) return "a braced initialiser";
    const std::unordered_map<std::uint32_t, Parser::LocalBuilt>::const_iterator l = p_.localBuilt_.find(var.v);
    return l != p_.localBuilt_.end() && l->second.defaulted ? "the read's constructor with default arguments" : std::string();
}

// R5-e: the constructor that builds such a local from its declarator's values typed under the binding, as constructorFor chooses.
std::string Templates::ownedLocal(syntax::NodeId var, const Substituted &s, const std::map<std::uint32_t, std::size_t> &calls, std::size_t *chosen) {
    const Type *cls = need(s, p_.declaredTypes_.at(var.v)).type->unqualified();
    if (p_.dependentType(cls) && autoVarType(var, s, false) != nullptr) cls = autoVarType(var, s, false)->unqualified();     // m8r5k47: `auto held = std::move(*a)`
    std::vector<const Type *> argTypes;
    const syntax::NodeId a = p_.syntaxTree_.node(var).count == 1 ? p_.syntaxTree_.child(var, 0) : syntax::NodeId();
    const std::map<std::uint32_t, std::size_t>::const_iterator k = a.valid() ? calls.find(a.v) : calls.end();
    const Type *r = k != calls.end() ? p_.lookup_.functions_[k->second].returns : nullptr;
    const Signature *f = nullptr;
    std::string why;
    // `T x(std::move(v))`: an xvalue of its own class, built as memberConstructor's moved member ([over.ics.rank]/3.2.3)
    if (r != nullptr && r->isRValueReference() && r->referent()->unqualified() == cls) {
        if (!(why = movedConstructor(cls, &f)).empty()) return why;
    } else if (r != nullptr && !r->isReference() && r->unqualified() == cls && !cls->hasDestructor() && !cls->nonTrivialCopy() &&
               !cls->polymorphic() && !cls->hasVirtualBase()) {
        // R5 (m8r5e65): `T x = f()`, a prvalue of its own trivially copied class - x is that object ([class.copy]/31), no constructor
        if (plainsHeld_ != nullptr && (p_.localBuilt_.count(var.v) != 0 || p_.resolutions_.count(var.v) != 0)) {
            (*plainsHeld_)[var.v] = cls;     // `iterator at = m.find(k)` over a dependent `k`: the read's guess at its constructor dropped
            *chosen = static_cast<std::size_t>(-1);
            return std::string();
        }
    } else if (r != nullptr && !r->isReference() && r->unqualified()->isStructOrUnion() && r->unqualified() != cls && returnsConverted_ != nullptr &&
               !r->unqualified()->hasDestructor()) {
        // `const_iterator at = t_.find(k)`: a prvalue of another class, built by x's `C(const D &)` ([dcl.init]/17.6.2)
        if (!(why = prvalueConverted(cls, r->unqualified(), var, "a class local from a prvalue of another class", &f)).empty()) return why;
    } else {
        if (!(why = callArgTypes(var, s, &calls, &argTypes, 0)).empty()) return why;
        const std::vector<bool> zeros = zeroLiterals(p_.syntaxTree_, var, 0);
        // `vector<T> keep(first, last)` over pointers: its constructor templates made for them, as the replay's declaration makes them
        bool scalars = argTypes.size() >= 2;
        for (const Type *t : argTypes) scalars = scalars && (t->isReference() ? t->referent() : t)->unqualified()->isScalar();
        const bool made = scalars && returnsConverted_ != nullptr && templateDeduces(Parser::constructorKey(cls->tag()), argTypes);
        if (made) instantiateConstructorTemplates(cls, argTypes, p_.syntaxTree_.node(var).loc);
        bool copies = true;     // a trivially copied class lvalue copied as its bytes, where the read laid its slot
        for (std::size_t q = 0; copies && q < argTypes.size(); q++)
            if (argTypes[q]->isReference() && argTypes[q]->referent()->unqualified()->isStructOrUnion())
                copies = argumentSlotRead(p_.syntaxTree_.child(var, static_cast<std::uint32_t>(q)));
        const bool empty = argTypes.empty() && p_.lookup_.overloadsOf(Parser::constructorKey(cls->tag())) == nullptr && cls->members().empty() &&
                           cls->bases().empty() && !cls->polymorphic() && !cls->hasDestructor();     // `C c;` of a comparator with no member: nothing built
        if (!empty && (f = constCopy(cls, argTypes)) == nullptr &&     // `T keep(v)` of a const lvalue: its copy constructor, no template's trial
            !(why = constructorFor(cls, argTypes, "a class local over the parameters", &f, Ranking::over(&zeros).withLosersBuilt().withTemplatesMade(made).withCopies(copies))).empty())
            return why;
    }
    *chosen = static_cast<std::size_t>(-1);     // copied as bytes, as the lowering's classLocal copies it: nothing recorded
    if (f == nullptr && (p_.destructorOf(cls) != nullptr || p_.localBuilt_.count(var.v) != 0 || p_.resolutions_.count(var.v) != 0))
        return "a class local over the parameters copied as bytes, with a destructor or the read's own constructor";
    if (f == nullptr) return std::string();
    if (f->isExplicit && p_.varForms_.count(var.v) != 0 && p_.varParens_.count(var.v) == 0)
        return "an explicit constructor from `= e`, which copy-initialisation does not consider";
    *chosen = static_cast<std::size_t>(f - &p_.lookup_.functions_[0]);
    return std::string();
}

// The type a call the instantiation chose records, a member's with `this` first (boundMemberCall); `id` the call's or its callee's node.
const Type *Templates::chosenType(const std::string &binding, std::uint32_t id) const {
    const Bound &b = bound_.at(binding);
    const std::map<std::uint32_t, const Type *>::const_iterator m = b.members.find(id);
    if (m != b.members.end()) return m->second;
    const Signature &f = p_.lookup_.functions_[b.calls.at(id)];
    return p_.types_.functionType(f.returns, f.params, f.variadic);
}

// What the replay's resolution of each call in `body` marks used ([basic.def.odr]/3), made for a body built from the read.
void Templates::callsUsed(syntax::NodeId body, const std::map<std::uint32_t, std::size_t> &calls) {
    for (std::vector<syntax::NodeId> work(1, body); !work.empty(); ) {
        const syntax::NodeId id = work.back();
        work.pop_back();
        for (std::uint32_t c = 0; c < p_.syntaxTree_.node(id).count; c++) work.push_back(p_.syntaxTree_.child(id, c));
        const std::map<std::uint32_t, std::size_t>::const_iterator chosen = calls.find(id.v);
        const syntax::Kind k = p_.syntaxTree_.node(id).kind;     // a Binary's, a Unary's or a Postfix's: boundOperator's or boundUnary's
        if ((k == syntax::Kind::Call || k == syntax::Kind::Binary || k == syntax::Kind::Unary || k == syntax::Kind::Postfix ||
             k == syntax::Kind::Cast || k == syntax::Kind::Assign || k == syntax::Kind::Subscript) && chosen != calls.end()) {     // a Cast's: R5-b's `T()`
            p_.noteUsed(chosen->second);
            continue;
        }
        if (k == syntax::Kind::Var && chosen != calls.end()) {     // R5-e's ownedLocal: its constructor, and the destructor its scope's end calls
            p_.noteUsed(chosen->second);
            const Signature *d = boundTemporary(chosen->second) != nullptr ? p_.destructorOf(boundTemporary(chosen->second)) : nullptr;
            if (d != nullptr) p_.noteUsed(static_cast<std::size_t>(d - &p_.lookup_.functions_[0]));
            continue;
        }
        const std::unordered_map<std::uint32_t, Local>::const_iterator local = k == syntax::Kind::Var ? p_.declaredLocals_.find(id.v) : p_.declaredLocals_.end();
        if (local != p_.declaredLocals_.end() && local->second.staticName.empty() && local->second.type != nullptr && !p_.dependentType(local->second.type)) {
            // a class local the read built: the constructor it chose and the destructor its scope's end calls
            const std::unordered_map<std::uint32_t, Parser::LocalBuilt>::const_iterator built = p_.localBuilt_.find(id.v);
            if (built != p_.localBuilt_.end() && !built->second.symbol.empty()) symbolUsed(built->second.symbol);
            const Type *cls = local->second.type->unqualified();
            while (cls->isArray()) cls = cls->pointee()->unqualified();
            const Signature *d = cls->isStructOrUnion() ? p_.destructorOf(cls) : nullptr;
            if (d != nullptr) p_.noteUsed(static_cast<std::size_t>(d - &p_.lookup_.functions_[0]));
        }
        if (chosen != calls.end() && p_.syntaxTree_.text(id).find('~') != std::string::npos)
            p_.noteUsed(chosen->second);     // `p[i].~T()`'s destructor, which destructorCall marks
        const std::unordered_map<std::uint32_t, Parser::RangeCalls>::const_iterator range = p_.rangeCalls_.find(id.v);
        if (k == syntax::Kind::For && range != p_.rangeCalls_.end()) {     // [stmt.ranged]/1: the read's begin, end and iterator operators
            const std::uint32_t used[5] = { range->second.begin, range->second.end, range->second.ne, range->second.deref, range->second.inc };
            for (std::uint32_t u : used)
                if (u != 0 && u < p_.resolvedTable_.size() && p_.resolvedTable_[u].what == Parser::Resolved::Call) symbolUsed(p_.resolvedTable_[u].symbol);
            continue;
        }
        const std::unordered_map<std::uint32_t, Parser::ReturnBuilt>::const_iterator ret = k == syntax::Kind::Return ? p_.returnBuilt_.find(id.v) : p_.returnBuilt_.end();
        if (ret != p_.returnBuilt_.end() && !ret->second.symbol.empty()) symbolUsed(ret->second.symbol);     // `return r;`: the constructor buildReturned chose
        for (const std::string &read : readChosen(id)) symbolUsed(read);
        const std::unordered_map<std::uint32_t, Parser::Resolved>::const_iterator r = p_.resolutions_.find(id.v);
        if (k != syntax::Kind::Call || r == p_.resolutions_.end() || r->second.what != Parser::Resolved::Call) continue;
        symbolUsed(r->second.symbol);
    }
}

// [temp.nondep]: what the read bound at a construct no binding changes - `v[i]`, `a + b`, `!a`, `a = b` over a class
// ([over.sub], [over.match.oper]), `it->m`'s operator-> hops ([over.ref]) and a class value's conversion function ([class.conv.fct]).
std::vector<std::string> Templates::readChosen(syntax::NodeId id) const {
    std::vector<std::string> chosen;
    const syntax::Kind k = p_.syntaxTree_.node(id).kind;
    const std::unordered_map<std::uint32_t, Parser::Resolved>::const_iterator r = p_.resolutions_.find(id.v);
    if ((k == syntax::Kind::Subscript || k == syntax::Kind::Binary || k == syntax::Kind::Unary || k == syntax::Kind::Postfix ||
         k == syntax::Kind::Assign) && r != p_.resolutions_.end() && r->second.what == Parser::Resolved::Call && !r->second.symbol.empty())
        chosen.push_back(r->second.symbol);
    const std::unordered_map<std::uint32_t, std::vector<std::uint32_t> >::const_iterator a = p_.arrowCalls_.find(id.v);
    for (std::size_t h = 0; a != p_.arrowCalls_.end() && h < a->second.size(); h++)
        if (a->second[h] < p_.resolvedTable_.size() && p_.resolvedTable_[a->second[h]].what == Parser::Resolved::Call) chosen.push_back(p_.resolvedTable_[a->second[h]].symbol);
    const std::unordered_map<std::uint32_t, std::uint32_t>::const_iterator c = p_.conversionCalls_.find(id.v);
    if (c != p_.conversionCalls_.end() && c->second < p_.resolvedTable_.size() && p_.resolvedTable_[c->second].what == Parser::Resolved::Call)
        chosen.push_back(p_.resolvedTable_[c->second].symbol);
    return chosen;
}

void Templates::madeUses(const std::string &symbol) {
    const Bound &b = bound_.at(symbol);
    callsUsed(b.read, b.calls);
    for (const std::pair<const std::uint32_t, std::size_t> &a : b.addresses) p_.noteUsed(a.second);
    for (const std::pair<const std::uint32_t, std::pair<std::size_t, const Type *> > &c : b.converts) p_.noteUsed(c.second.first);
    for (const std::pair<const std::uint32_t, std::pair<std::size_t, const Type *> > &a : b.arrows) p_.noteUsed(a.second.first);
    for (const std::pair<const std::uint32_t, RangeMade> &r : b.ranges) p_.noteUsed(r.second.begin), p_.noteUsed(r.second.end);
    for (const std::pair<const std::uint32_t, std::pair<std::string, const Type *> > &r : b.returns) symbolUsed(r.second.first);     // `return a;`'s copy or move
    for (std::map<std::uint32_t, std::pair<std::string, const Type *> >::const_iterator a = b.assigns.begin(); a != b.assigns.end(); ++a)
        for (std::size_t q = 0; q < p_.lookup_.functions_.size(); q++)     // the operator= assignValue marks used
            if (p_.lookup_.functions_[q].symbol == a->second.first) { p_.noteUsed(q); break; }
    for (std::map<std::uint32_t, Deleted>::const_iterator d = b.deletes.begin(); d != b.deletes.end(); ++d)
        for (std::size_t q = 0; q < p_.lookup_.functions_.size() && !(d->second.dtor + d->second.ctor).empty(); q++)     // the destructor
            if (p_.lookup_.functions_[q].symbol == d->second.dtor + d->second.ctor) { p_.noteUsed(q); break; }     // or constructor called
    for (std::map<std::uint32_t, Deleted>::const_iterator d = b.deletes.begin(); d != b.deletes.end(); ++d)
        for (const std::pair<const std::uint32_t, std::pair<std::size_t, const Type *> > &c : d->second.copies) p_.noteUsed(c.second.first);
}

// -check=templates: a function the replay of `symbol` used that the made body would not mark, held until the unit is read.
// `chosen`: what else the made body notes by name - its members' constructors, its pads' and guards' destructors.
void Templates::usesApart(const std::string &symbol, const std::vector<std::pair<std::string, std::size_t> > &seen, const std::string &place,
                          const std::string &census, const std::vector<std::string> &chosen) {
    if (bound_.count(symbol) == 0) return;
    std::vector<std::size_t> made, *const outer = p_.candidateUses_;
    p_.candidateUses_ = &made;
    madeUses(symbol);
    p_.candidateUses_ = outer;
    madeSymbols_.insert(symbol);
    madeMarked_.insert(made.begin(), made.end());
    madeMarked_.insert(bound_.at(symbol).shapeUses.begin(), bound_.at(symbol).shapeUses.end());
    madeNamed_.insert(chosen.begin(), chosen.end());
    for (const std::pair<std::string, std::size_t> &u : seen)
        if (u.first == symbol && u.second < p_.lookup_.functions_.size()) apart_.push_back(Apart{ place, census, u.second });
}

// A use the replay alone made fails only where the unit marks it nowhere else: no replayed body, and no made body, reaches it.
// Only a body made on its use can go missing: a function the unit defined outright, not inline, is emitted by name.
void Templates::settleApart() {
    std::set<std::size_t> reached(madeMarked_);
    for (const std::pair<std::string, std::size_t> &u : unitUses_)
        if (madeSymbols_.count(u.first) == 0) reached.insert(u.second);
    for (std::size_t q = 0; q < p_.lookup_.functions_.size(); q++)
        if (madeNamed_.count(p_.lookup_.functions_[q].symbol) != 0) reached.insert(q);
    for (bool grew = true; grew; ) {     // what a reached function's deferred uses mark when it is marked
        grew = false;
        for (const std::pair<std::size_t, std::size_t> &e : unitCascades_)
            if (reached.count(e.first) != 0 && reached.insert(e.second).second) grew = true;
    }
    // A class's member defined out of line is replayed once any of its overloads is used, its constructors once any is.
    std::set<std::string> asked;
    for (std::size_t q : reached)
        if (q < p_.lookup_.functions_.size() && !p_.lookup_.functions_[q].owner.empty())
            asked.insert(p_.lookup_.functions_[q].owner + "|" + p_.lookup_.functions_[q].name);
    // Only a body made on its use can go missing: one the unit defined as written, no template's and none implicit, is held and reached by name.
    const Program *unit = p_.unit_ != nullptr ? p_.unit_ : p_.current_;
    std::set<std::string> defined, outright;
    for (const Function &g : unit->functions) {
        defined.insert(g.symbol());
        if (!g.isInline()) outright.insert(g.symbol());
    }
    std::set<std::string> failed;
    for (const Apart &a : apart_) {
        const Signature &f = p_.lookup_.functions_[a.used];
        const std::string &symbol = f.symbol;
        const bool written = !f.implicit && !f.fromTemplate && f.owner.find('<') == std::string::npos && defined.count(symbol) != 0;
        const bool outOfLine = !f.owner.empty() && !f.implicit && !f.inlineBody && !f.fromTemplate && asked.count(f.owner + "|" + f.name) != 0;
        if (reached.count(a.used) != 0 || outright.count(symbol) != 0 || written || outOfLine || !failed.insert(a.place).second) continue;
        builtFailed_.push_back(a.place + "used apart: " + symbol);
        if (--madeCensus_[a.census + "equal"] == 0) madeCensus_.erase(a.census + "equal");
        madeCensus_[a.census + "differ: used apart: " + symbol]++;
    }
    apart_.clear();
}

std::size_t Templates::functionOf(const std::string &read) const {
    const std::string symbol = symbolUnder(read);
    std::size_t q = 0;
    while (q < p_.lookup_.functions_.size() && p_.lookup_.functions_[q].symbol != symbol) q++;
    return q;
}

void Templates::symbolUsed(const std::string &read) {
    const std::size_t q = functionOf(read);
    if (q < p_.lookup_.functions_.size()) p_.noteUsed(q);
}


// A struct of the unit, or a class template's specialization the instantiation completed: substShape asks either at the
// member the body reaches - public, a scalar or an array of one, not in a virtual base, an anonymous union or two bases.
std::string Templates::boundClass(const Type &t) const {
    if (t.isArray()) return "an array";
    if (t.isReference()) {
        const Type *r = t.referent()->unqualified();
        const char *to = r->isScalar() ? "a scalar" : r->isArray() ? "an array" : r->isStructOrUnion() ? "a class" : "another type";
        return std::string(t.isRValueReference() ? "an rvalue" : "an lvalue") + " reference to " + to;
    }
    if (t.kind() == Kind::Union) return "a union";
    if (t.isFunction()) return "a function type";
    if (t.kind() != Kind::Struct) return t.isVoid() ? "void" : "a type that is no class";
    if (!t.templateName().empty() && !t.isComplete()) return "a class template's specialization the instantiation has not completed";
    return std::string();
}

bool Templates::overRead(const Type *read) const {
    const Type *e = read;
    while (e->isReference() || e->isPointer() || e->isArray()) e = e->isReference() ? e->referent() : e->pointee();
    return p_.dependentType(read) || readIds_.count(e->unqualified()) != 0;
}

// `t`, `*p`, `p[i]` or `(t)` where `t` names a bound class (a reference to one) and `p` a pointer to one: no copy is made of it.
// Without a class bound, the class is one the read named over the parameters (`basic_string<C> &`), which an id answers.
bool Templates::boundObject(syntax::NodeId id, const Substituted &s, bool classBound) {
    bool unnamed = false;
    return boundObjectType(id, s, classBound, &unnamed) != nullptr || unnamed;
}

// boundObject's class, its cv kept; null with `unnamed` where it is `*e` or `e[i]` of no resolved name. A read type over the
// parameters by `need`: the class it names (`const Str<C> &`, `const vector<T> &`) made, as callArgTypes types a local.
const Type *Templates::boundObjectType(syntax::NodeId id, const Substituted &s, bool classBound, bool *unnamed) {
    const syntax::Tree &st = p_.syntaxTree_;
    const syntax::Node n = st.node(id);
    if (n.kind == syntax::Kind::Paren && n.count == 1) return boundObjectType(st.child(id, 0), s, classBound, unnamed);
    const bool deref = (n.kind == syntax::Kind::Unary && st.text(id) == "*" && n.count == 1) || (n.kind == syntax::Kind::Subscript && n.count == 2);
    syntax::NodeId named = deref ? st.child(id, 0) : id;
    if (deref && n.kind == syntax::Kind::Unary) {     // `*++p`, `*p++`: p's own element, p a pointer under the binding
        syntax::NodeId o = named;
        while (st.node(o).kind == syntax::Kind::Paren && st.node(o).count == 1) o = st.child(o, 0);
        const syntax::Node on = st.node(o);
        const syntax::NodeId p = (on.kind == syntax::Kind::Unary || on.kind == syntax::Kind::Postfix) && on.count == 1 &&
                                 (st.text(o) == "++" || st.text(o) == "--") ? st.child(o, 0) : syntax::NodeId();
        const std::unordered_map<std::uint32_t, Parser::Resolved>::const_iterator pr = p.valid() ? p_.resolutions_.find(p.v) : p_.resolutions_.end();
        const Type *pt = p.valid() && st.node(p).kind == syntax::Kind::Name && pr != p_.resolutions_.end() && pr->second.type != nullptr
                         ? substitute(s, pr->second.type).type : nullptr;
        if (pt != nullptr && pt->isReference()) pt = pt->referent();
        if (pt != nullptr && !p_.dependentType(pt) && pt->isPointer()) named = p;
    }
    const std::unordered_map<std::uint32_t, Parser::Resolved>::const_iterator r = p_.resolutions_.find(named.v);
    // R5-c: `*f()` or `f()[i]`, f returning a pointer to no class under the binding (basic_string's `p()[i]`): no class's object.
    const Type *f = deref && st.node(named).kind == syntax::Kind::Call && r != p_.resolutions_.end() && r->second.type != nullptr &&
                    r->second.type->isFunction() ? substitute(s, r->second.type).type : nullptr;
    const Type *fr = f != nullptr && f->isFunction() && !p_.dependentType(f->returns()) ? f->returns() : nullptr;
    if (fr != nullptr && fr->isPointer() && !fr->pointee()->unqualified()->isStructOrUnion()) return nullptr;
    if (fr != nullptr && fr->isPointer() && fr->pointee()->unqualified()->isComplete()) return fr->pointee();     // step 12: of a class
    const Type *element = deref && st.node(named).kind == syntax::Kind::Member ? memberElement(named, s) : nullptr;
    if (element != nullptr) return element->isScalar() ? nullptr : element;     // a scalar element is no class's object
    if (deref && classBound) {     // `m[i][j]`, `*p[i]`: an element of an element
        const Type *e = pointedThrough(named, s);
        if (e != nullptr && e->isPointer() && e->pointee()->unqualified()->isStructOrUnion()) return e->pointee();
        if (e != nullptr && e->isPointer() && e->pointee()->isScalar()) return nullptr;     // deque<int>'s `map_[b][i]`: a scalar element
    }
    if (st.node(named).kind != syntax::Kind::Name || r == p_.resolutions_.end() || r->second.type == nullptr) return *unnamed = deref, nullptr;
    const Type *t = (overRead(r->second.type) ? need(s, r->second.type) : substitute(s, r->second.type)).type;
    if (!deref && (t == nullptr || p_.dependentType(t))) t = autoLocalType(named, s, classBound);     // `pad != m.end()`, `auto pad = m.find(k)`
    if (t == nullptr) return nullptr;
    if (t->isReference()) t = t->referent();
    if (deref) t = t->isPointer() ? t->pointee() : nullptr;
    return t != nullptr && t->unqualified()->isStructOrUnion() && (classBound || overRead(r->second.type)) ? t : nullptr;
}

// The type of `*e` or `e[i]` where e is a name or such an element itself, each a pointer under the binding; null otherwise.
const Type *Templates::pointedThrough(syntax::NodeId id, const Substituted &s) const {
    const syntax::Tree &st = p_.syntaxTree_;
    while (st.node(id).kind == syntax::Kind::Paren && st.node(id).count == 1) id = st.child(id, 0);
    const syntax::Node n = st.node(id);
    if (!((n.kind == syntax::Kind::Unary && st.text(id) == "*" && n.count == 1) || (n.kind == syntax::Kind::Subscript && n.count == 2))) return nullptr;
    syntax::NodeId o = st.child(id, 0);
    while (st.node(o).kind == syntax::Kind::Paren && st.node(o).count == 1) o = st.child(o, 0);
    const Type *t = pointedThrough(o, s);
    if (t == nullptr) {
        const std::unordered_map<std::uint32_t, Parser::Resolved>::const_iterator r = p_.resolutions_.find(o.v);
        if (st.node(o).kind != syntax::Kind::Name || r == p_.resolutions_.end() || r->second.type == nullptr) return nullptr;
        t = substitute(s, r->second.type).type;
        if (t != nullptr && t->isReference()) t = t->referent();
    }
    if (t == nullptr || p_.dependentType(t) || !(t->isPointer() || t->isArray())) return nullptr;
    return t->pointee();
}

// `at[k]` of a local whose class no binding changes (`std::map<int, int> at`), or of a lambda's capture of one: that class; else null.
const Type *Templates::localSubscriptObject(syntax::NodeId id) const {
    const syntax::Tree &st = p_.syntaxTree_;
    if (st.node(id).kind != syntax::Kind::Subscript || st.node(id).count != 2) return nullptr;
    const std::unordered_map<std::uint32_t, Parser::Resolved>::const_iterator r = p_.resolutions_.find(st.child(id, 0).v);
    const bool captured = r != p_.resolutions_.end() && r->second.what == Parser::Resolved::Member && shapedClosure_ != nullptr &&
                          shapedClosure_->findMember(st.text(st.child(id, 0))) != nullptr;
    const Type *t = st.node(st.child(id, 0)).kind == syntax::Kind::Name && r != p_.resolutions_.end() && (r->second.what == Parser::Resolved::Local || captured) &&
                    r->second.type != nullptr && !p_.dependentType(r->second.type) ? r->second.type : nullptr;
    if (t != nullptr && t->isReference()) t = t->referent();
    return t != nullptr && t->unqualified()->isStructOrUnion() && t->unqualified()->isComplete() ? t : nullptr;
}

// R5: `a[i]` of a class the read named over its parameter whose operator[], memberCallOn's pick, gives a scalar (vector's `==`
// over `a[i] == b[i]`): a built-in operator's operand, no class's object.
bool Templates::scalarElement(syntax::NodeId id, const Substituted &s, const std::map<std::uint32_t, std::size_t> &calls) {
    const syntax::Tree &st = p_.syntaxTree_;
    while (st.node(id).kind == syntax::Kind::Paren && st.node(id).count == 1) id = st.child(id, 0);
    const Type *over = st.node(id).kind == syntax::Kind::Subscript && needing_ != nullptr ? overReadObject(id, s) : nullptr;
    if (over == nullptr) over = localSubscriptObject(id);
    const Type *full = nullptr;
    std::size_t chosen = 0;
    if (over == nullptr || !memberCallOn(id, s, calls, over, "operator[]", &chosen, &full).empty() || full == nullptr) return false;
    const Type *rt = p_.lookup_.functions_[chosen].returns;
    return (rt->isReference() ? rt->referent() : rt)->unqualified()->isScalar();
}

// `a[i]` as scalarElement's, its operator[] giving an lvalue of a complete class (vector's `==` over `a[i] == b[i]` of a struct): that class.
const Type *Templates::classElement(syntax::NodeId id, const Substituted &s, const std::map<std::uint32_t, std::size_t> &calls) {
    const syntax::Tree &st = p_.syntaxTree_;
    while (st.node(id).kind == syntax::Kind::Paren && st.node(id).count == 1) id = st.child(id, 0);
    if (st.node(id).kind != syntax::Kind::Subscript || st.node(id).count != 2) return nullptr;
    const Type *over = needing_ != nullptr ? overReadObject(id, s) : nullptr;
    if (over == nullptr && p_.resolutions_.count(id.v) == 0) over = localSubscriptObject(id);
    const Type *full = nullptr;
    std::size_t chosen = 0;
    if (over == nullptr || !memberCallOn(id, s, calls, over, "operator[]", &chosen, &full).empty() || full == nullptr) return nullptr;
    const Type *rt = p_.lookup_.functions_[chosen].returns;
    if (!rt->isReference() || rt->isRValueReference()) return nullptr;
    const Type *e = rt->referent();
    return e->unqualified()->isStructOrUnion() && e->unqualified()->isComplete() ? e : nullptr;
}

// `*it` or `it[i]` of a class by value or reference: its operator's object, which no assignment here reaches (`*out = v`).
bool Templates::classDeref(syntax::NodeId id, const Substituted &s) {
    const syntax::Tree &st = p_.syntaxTree_;
    const syntax::Node n = st.node(id);
    if (!((n.kind == syntax::Kind::Unary && st.text(id) == "*" && n.count == 1) || (n.kind == syntax::Kind::Subscript && n.count == 2))) return false;
    const std::unordered_map<std::uint32_t, Parser::Resolved>::const_iterator r = p_.resolutions_.find(st.child(id, 0).v);
    if (st.node(st.child(id, 0)).kind != syntax::Kind::Name || r == p_.resolutions_.end() || r->second.type == nullptr) return false;
    const Type *t = (overRead(r->second.type) ? need(s, r->second.type) : substitute(s, r->second.type)).type;
    if (t != nullptr && t->isReference()) t = t->referent();
    return t != nullptr && t->unqualified()->isStructOrUnion();
}

// m8r5k45: a local declared plain `auto` whose read type stays dependent (std::__sort_swap's `held`): the type its initialiser
// gives - `*p`, `p[i]` or `std::move` of one - at the nearest `var` before the name declaring that local (autoVarType's); else null.
const Type *Templates::autoLocalType(syntax::NodeId name, const Substituted &s, bool classBound) {
    const syntax::Tree &st = p_.syntaxTree_;
    while (st.node(name).kind == syntax::Kind::Paren && st.node(name).count == 1) name = st.child(name, 0);
    const std::unordered_map<std::uint32_t, Parser::Resolved>::const_iterator r = p_.resolutions_.find(name.v);
    if (st.node(name).kind != syntax::Kind::Name || r == p_.resolutions_.end() || r->second.what != Parser::Resolved::Local ||
        r->second.type == nullptr || !p_.dependentType(r->second.type) || r->second.type->isReference())
        return nullptr;
    for (std::uint32_t k = name.v; k-- > 1; ) {
        const auto dl = p_.declaredLocals_.find(k);
        if (dl == p_.declaredLocals_.end() || dl->second.serial != r->second.serial || dl->second.name != st.text(name)) continue;
        const auto dt = p_.declaredTypes_.find(k);
        return dt != p_.declaredTypes_.end() && dt->second == r->second.type ? autoVarType(syntax::NodeId(k), s, classBound) : nullptr;
    }
    return nullptr;
}

const Type *Templates::autoVarType(syntax::NodeId var, const Substituted &s, bool classBound) {
    const syntax::Tree &st = p_.syntaxTree_;
    const auto dt = p_.declaredTypes_.find(var.v);
    if (st.node(var).kind != syntax::Kind::Var || st.node(var).count != 1 || dt == p_.declaredTypes_.end() || p_.declaredLocals_.count(var.v) == 0 ||
        !p_.dependentType(dt->second) || dt->second->isReference())
        return nullptr;
    syntax::NodeId e = st.child(var, 0);
    while (st.node(e).kind == syntax::Kind::Paren && st.node(e).count == 1) e = st.child(e, 0);
    const Type *t = returnedByFixed(e, s);
    if (st.node(e).kind == syntax::Kind::Call && st.node(e).count == 2 && st.text(st.child(e, 0)) == "std::move") e = st.child(e, 1);
    const syntax::Kind ek = st.node(e).kind;
    if (t == nullptr && ((ek == syntax::Kind::Unary && st.text(e) == "*") || ek == syntax::Kind::Subscript)) {     // `*p` or `p[i]` alone
        bool unnamed = false;
        const Type *c = boundObjectType(e, s, classBound, &unnamed);
        const Type *element = c != nullptr || unnamed ? nullptr : pointedThrough(e, s);     // R5: `auto pivot = *from` of a scalar element
        t = c != nullptr ? c->unqualified() : element != nullptr && element->isScalar() && !element->isMemberPointer() ? element->unqualified() : nullptr;
    }
    return t != nullptr && dt->second->isConst() ? p_.types_.withConst(t) : t;     // `const auto`
}

// `auto at = m.find(k)`, `k` over the parameters: what the function memberCallOn picks returns, its reference and cv dropped.
const Type *Templates::returnedByFixed(syntax::NodeId call, const Substituted &s) {
    const syntax::Tree &st = p_.syntaxTree_;
    const syntax::NodeId callee = st.node(call).kind == syntax::Kind::Call && st.node(call).count != 0 ? st.child(call, 0) : syntax::NodeId();
    const Type *fixed = callee.valid() && st.node(callee).kind == syntax::Kind::Member ? fixedObjectClass(callee) : nullptr;
    if (fixed == nullptr) return nullptr;
    const std::string &name = st.text(callee);
    std::size_t chosen = 0;
    const Type *full = nullptr;
    if (!memberCallOn(call, s, std::map<std::uint32_t, std::size_t>(), fixed, name.substr(name.compare(0, 2, "->") == 0 ? 2 : 1), &chosen, &full).empty())
        return nullptr;
    const Type *r = p_.lookup_.functions_[chosen].returns;
    r = (r->isReference() ? r->referent() : r)->unqualified();
    return (r->isScalar() && !r->isMemberPointer()) || (r->isStructOrUnion() && r->isComplete() && r->kind() != Kind::Union) ? r : nullptr;
}

// m8r5k47: a read frame's 'd' of such a local - every `var` of its serial, name and read type, which must agree; else null.
const Type *Templates::autoFrameType(const FrameEvent &d, const Substituted &s) {
    if (d.var != 0) return autoVarType(syntax::NodeId(d.var), s, false);
    const Type *out = nullptr;
    for (const auto &dl : p_.declaredLocals_) {
        if (dl.second.serial != d.serial || dl.second.name != d.name) continue;
        const auto dt = p_.declaredTypes_.find(dl.first);
        if (dt == p_.declaredTypes_.end() || dt->second != d.type) continue;
        const Type *c = autoVarType(syntax::NodeId(dl.first), s, false);
        if (c == nullptr || (out != nullptr && out != c)) return nullptr;
        out = c;
    }
    return out;
}

// `*p` of a parameter or local whose type under the binding is a pointer to a complete class: that class; else null.
const Type *Templates::pointedClass(syntax::NodeId id, const Substituted &s) {
    const syntax::Tree &st = p_.syntaxTree_;
    while (st.node(id).kind == syntax::Kind::Paren && st.node(id).count == 1) id = st.child(id, 0);
    if (!(st.node(id).kind == syntax::Kind::Unary && st.text(id) == "*" && st.node(id).count == 1)) return nullptr;
    const syntax::NodeId p = st.child(id, 0);
    const std::unordered_map<std::uint32_t, Parser::Resolved>::const_iterator r = p_.resolutions_.find(p.v);
    if (st.node(p).kind != syntax::Kind::Name || r == p_.resolutions_.end() || r->second.what != Parser::Resolved::Local || r->second.type == nullptr) return nullptr;
    const Type *t = need(s, r->second.type).type;
    if (t != nullptr && t->isReference()) t = t->referent();
    return t != nullptr && !p_.dependentType(t) && t->isPointer() && t->pointee()->unqualified()->isStructOrUnion() &&
           t->pointee()->unqualified()->isComplete() ? t->pointee() : nullptr;
}

// A local or parameter by name whose type under the binding is an array of scalars (past a reference); else null.
const Type *Templates::arrayLocal(syntax::NodeId id, const Substituted &s) {
    const syntax::Tree &st = p_.syntaxTree_;
    while (st.node(id).kind == syntax::Kind::Paren && st.node(id).count == 1) id = st.child(id, 0);
    const std::unordered_map<std::uint32_t, Parser::Resolved>::const_iterator r = p_.resolutions_.find(id.v);
    if (st.node(id).kind != syntax::Kind::Name || r == p_.resolutions_.end() || r->second.what != Parser::Resolved::Local || r->second.type == nullptr) return nullptr;
    const Type *t = need(s, r->second.type).type;
    if (t != nullptr && t->isReference()) t = t->referent();
    return t != nullptr && !p_.dependentType(t) && scalarArray(t->unqualified()) ? t : nullptr;
}

// A local or parameter by name whose type under the binding is a scalar but a member pointer (past a reference); else null.
const Type *Templates::scalarLocal(syntax::NodeId id, const Substituted &s) {
    const syntax::Tree &st = p_.syntaxTree_;
    while (st.node(id).kind == syntax::Kind::Paren && st.node(id).count == 1) id = st.child(id, 0);
    const std::unordered_map<std::uint32_t, Parser::Resolved>::const_iterator r = p_.resolutions_.find(id.v);
    if (st.node(id).kind != syntax::Kind::Name || r == p_.resolutions_.end() || r->second.what != Parser::Resolved::Local || r->second.type == nullptr) return nullptr;
    const Type *t = need(s, r->second.type).type;     // as callArgTypes types a local
    if (t != nullptr && t->isReference()) t = t->referent();
    return t != nullptr && !p_.dependentType(t) && t->isScalar() && !t->isMemberPointer() ? t : nullptr;
}

// R5-d: `a = b` of one class, each a name, `*p` or `p[i]` boundObject answers - the operator= assignValue calls (copyAssignFor,
// the lvalue's), or the class's bytes; on `assigns` by the value's node, as `a.m = b.m`'s.
std::string Templates::boundAssign(syntax::NodeId id, const Substituted &s, bool classBound,
                                   std::map<std::uint32_t, std::pair<std::string, const Type *> > *assigns, std::vector<std::uint32_t> *byCall) {
    const syntax::Tree &st = p_.syntaxTree_;
    bool unnamed = false;
    const Type *to = st.node(id).count == 2 ? boundObjectType(st.child(id, 0), s, classBound, &unnamed) : nullptr;
    const Type *from = st.node(id).count == 2 ? boundObjectType(st.child(id, 1), s, classBound, &unnamed) : nullptr;
    // `a = std::move(b)`: b's xvalue, the move assignment where the class declares one (copyAssignFor's rvalue).
    const syntax::NodeId v = st.node(id).count == 2 ? st.child(id, 1) : syntax::NodeId();
    bool moved = from == nullptr && v.valid() && st.node(v).kind == syntax::Kind::Call && st.node(v).count == 2 && st.text(st.child(v, 0)) == "std::move";
    if (moved) from = boundObjectType(st.child(v, 1), s, classBound, &unnamed);
    if (from == nullptr && v.valid()) from = autoLocalType(moved ? st.child(v, 1) : v, s, classBound);     // `*b = std::move(held)`
    if (to == nullptr && st.node(id).count == 2) to = fixedLvalueClass(st.child(id, 0));     // [temp.nondep]: `blk.out = live`
    if (from == nullptr && v.valid() && !moved) from = fixedLvalueClass(v);
    const std::unordered_map<std::uint32_t, Parser::Resolved>::const_iterator tr = v.valid() ? p_.resolutions_.find(v.v) : p_.resolutions_.end();
    bool fixedArgs = v.valid() && st.node(v).kind == syntax::Kind::Call;     // `id_ = id(n)`: a prvalue the read built whole
    for (std::uint32_t c = 1; fixedArgs && c < st.node(v).count; c++)
        fixedArgs = (st.node(st.child(v, c)).marks & (syntax::TypeDependent | syntax::DependentName | syntax::ValueDependent)) == 0;
    const bool valueInit = from == nullptr && to != nullptr && fixedArgs && tr != p_.resolutions_.end() &&
                           tr->second.what == Parser::Resolved::Temporary && tr->second.type != nullptr && !p_.dependentType(tr->second.type) &&
                           tr->second.type->unqualified() == to->unqualified();     // `cur = Block();`: a prvalue its move assignment takes
    if (valueInit) from = tr->second.type->unqualified(), moved = true;
    const bool dependentCall = from == nullptr && to != nullptr && byCall != nullptr && st.node(v).kind == syntax::Kind::Call && st.node(v).count != 0 &&
                               st.node(st.child(v, 0)).kind == syntax::Kind::Name &&
                               ((st.node(st.child(v, 0)).marks & syntax::DependentName) != 0 || functorCallee(st.child(v, 0), s));     // `effects[k] = effectsOf(e.ins)`
    if (dependentCall && st.text(id) == "=" && !to->isConst() && to->unqualified()->isComplete()) {     // `c = controlOf(e.ins)`: once it is chosen
        byCall->push_back(id.v);
        return std::string();
    }
    if (st.text(id) != "=" || to == nullptr || from == nullptr || to->unqualified() != from->unqualified() || to->isConst() || !to->unqualified()->isComplete() ||
        (moved && from->isConst()))
        return "an assignment over a class's object other than `a = b` of one class by name, `*p` or `p[i]`";
    return assignOperator(to->unqualified(), moved, v, assigns);
}

// R5-d: the operator= `a = b` of class `cls` calls (copyAssignFor, the move one for an rvalue), on `assigns` by the value's node.
std::string Templates::assignOperator(const Type *cls, bool moved, syntax::NodeId v,
                                      std::map<std::uint32_t, std::pair<std::string, const Type *> > *assigns) {
    const Signature *op = p_.copyAssignFor(cls, moved);
    if (op != nullptr && (op->access != Access::Public || op->deleted || op->params.empty() || !op->params[0]->isReference()))
        return "an assignment over a class's object whose operator= is other than public or by reference, which the replay checks";
    if (op == nullptr) {
        const Signature *mv = p_.classes_.moveConstructorOf(cls);
        if (mv != nullptr && !mv->implicit) return "an assignment over a class's object whose copy assignment its move constructor deletes";
    }
    if (op != nullptr) (*assigns)[v.v] = std::make_pair(op->symbol, p_.assignCallType(cls, *op));
    return std::string();
}

// R5-d: a binary operator over two of boundObject's lvalues, its function the one resolveOperator ranks (Overload::chooseOperator)
// where no template of that name deduces and every operand binds a reference to its own class; on `calls`, a member's on `members`.
std::string Templates::boundOperator(syntax::NodeId id, const Substituted &s, bool classBound, std::map<std::uint32_t, std::size_t> *calls,
                                     std::map<std::uint32_t, const Type *> *members) {
    const syntax::Tree &st = p_.syntaxTree_;
    std::vector<const Type *> argTypes;
    bool prvalue = false, leftPrvalue = false;
    const std::string operands = operatorOperands(id, s, classBound, &argTypes, &prvalue, &leftPrvalue);
    if (!operands.empty()) return operands;
    const Type *l = argTypes[0]->referent(), *r = argTypes[1]->referent();
    const std::string name = "operator" + st.text(id);
    const Type *declaring = l->unqualified()->isStructOrUnion() ? p_.declaringClassOf(l->unqualified(), name) : nullptr;
    bool binaryMember = declaring != nullptr && memberTemplates_.count(declaring->tag() + "::" + name) != 0;     // a member of two operands
    if (const std::vector<std::size_t> *set = declaring != nullptr ? p_.lookup_.overloadsOf(declaring->tag() + "::" + name) : nullptr)
        for (std::size_t f : *set) binaryMember = binaryMember || p_.lookup_.functions_[f].isStaticMember || !p_.lookup_.functions_[f].params.empty();
    const std::map<std::string, std::vector<TemplateDecl> >::const_iterator t = fnTemplates_.find(name);
    for (std::size_t k = 0; t != fnTemplates_.end() && k < t->second.size(); k++) {
        std::vector<const Type *> binding;
        std::vector<long long> values;
        Packs packs;
        std::string ignored;
        if (deduceTemplateArguments(t->second[k], argTypes, &binding, &values, &packs, &ignored))     // step 3: asked as a call's (requestCall)
            return prvalue && !leftPrvalue ? "a binary operator over a class's object and a call's class by value a function template of that name deduces for"
                 : !binaryMember ? std::string(DeducedCall)
                                        : "a binary operator over a class's object a function template of that name deduces for beside a member operator";
    }
    if (declaring != nullptr && memberTemplates_.count(declaring->tag() + "::" + name) != 0)
        return "a binary operator over a class's object its class declares a member template of, which the replay instantiates";
    std::size_t chosen = 0;
    bool member = false;
    const std::string why = operatorChosen(name, l, r, false, &chosen, &member, prvalue, leftPrvalue, st.node(id).kind == syntax::Kind::Assign);
    if (!why.empty()) return why;
    if (!member) { (*calls)[id.v] = chosen; return std::string(); }     // no comma: the lowering copies no class out of one
    const Signature &f = p_.lookup_.functions_[chosen];
    const Type *owner = p_.lookup_.findMemberOwner(l->unqualified(), name);
    if (owner != l->unqualified()) return "a binary operator over a class's object its base declares, whose conversion the replay lays a slot for";
    if (f.access != Access::Public || f.isVirtual || f.isStaticMember || f.refThis != RefQual::None)
        return "a binary operator over a class's object whose member operator is other than public, non-virtual and unqualified";
    std::vector<const Type *> params(1, p_.types_.pointerTo(f.constThis ? p_.types_.withConst(owner) : owner));
    params.insert(params.end(), f.params.begin(), f.params.end());
    (*calls)[id.v] = chosen, (*members)[id.v] = p_.types_.functionType(f.returns, params, f.variadic);
    return std::string();
}

// R5-d steps 13, 15: `*a`, `++a`, `a--`, a boundObject's complete class with an overloaded operator - chooseOperator's pick (a postfix's
// with its dummy int), as the read's resolveOperator, where no template of that name deduces; returning void, a scalar, a reference to
// a scalar or a class, or a class with no destructor by value. On `calls`, a member's on `members`.
std::string Templates::boundUnary(syntax::NodeId id, const Substituted &s, bool classBound, std::map<std::uint32_t, std::size_t> *calls,
                                  std::map<std::uint32_t, const Type *> *members) {
    const syntax::Tree &st = p_.syntaxTree_;
    bool unnamed = false;
    const Type *l = st.node(id).count == 1 ? boundObjectType(st.child(id, 0), s, classBound, &unnamed) : nullptr;
    if (l == nullptr || !l->unqualified()->isComplete()) return "a unary operator over a class's object other than of a class lvalue by name, `*p` or `p[i]`";
    const std::string name = "operator" + st.text(id);
    const bool postfix = st.node(id).kind == syntax::Kind::Postfix;
    const std::map<std::string, std::vector<TemplateDecl> >::const_iterator t = fnTemplates_.find(name);
    std::vector<const Type *> argTypes(1, p_.types_.referenceTo(l));
    if (postfix) argTypes.push_back(p_.types_.intType());
    for (std::size_t k = 0; t != fnTemplates_.end() && k < t->second.size(); k++) {
        std::vector<const Type *> binding;
        std::vector<long long> values;
        Packs packs;
        std::string ignored;
        if (deduceTemplateArguments(t->second[k], argTypes, &binding, &values, &packs, &ignored))
            return "a unary operator over a class's object a function template of that name deduces for, which the replay instantiates";
    }
    const Type *declaring = p_.declaringClassOf(l->unqualified(), name);
    if (declaring != nullptr && memberTemplates_.count(declaring->tag() + "::" + name) != 0)
        return "a unary operator over a class's object its class declares a member template of, which the replay instantiates";
    RankedArgument a, zero;
    a.type = TypeTable::id(l), a.lvalue = true;
    zero.type = TypeTable::id(p_.types_.intType());
    std::size_t chosen = 0;
    std::string ambiguous;
    const OperatorChoice choice = p_.overload_.chooseOperator(name, a, true, postfix ? &zero : nullptr, &chosen, &ambiguous);
    if (choice == OperatorChoice::None || !ambiguous.empty()) return "a unary operator over a class's object no one operator answers, which the replay refuses";
    const Signature &f = p_.lookup_.functions_[chosen];
    const bool member = choice == OperatorChoice::Member;
    const std::size_t self = member ? 0u : 1u;
    const Type *ret = f.returns->isReference() ? f.returns->referent() : f.returns;
    const bool classRet = ret->unqualified()->isStructOrUnion() && ret->unqualified()->isComplete() && !f.returns->isRValueReference() &&
                          (f.returns->isReference() || !ret->unqualified()->hasDestructor());
    if (f.variadic || f.deleted || f.fromTemplate || !(ret->isVoid() || ret->isScalar() || classRet) ||
        f.params.size() != self + (postfix ? 1u : 0u) || (postfix && f.params[self]->unqualified() != p_.types_.intType()) ||
        (!member && (!f.params[0]->isReference() || f.params[0]->isRValueReference() || f.params[0]->referent()->unqualified() != l->unqualified() ||
                     (l->isConst() && !f.params[0]->referent()->isConst()))))
        return "a unary operator over a class's object whose operator takes other than a reference to its class or returns other than a scalar";
    if (!member) { (*calls)[id.v] = chosen; return std::string(); }
    const Type *owner = p_.lookup_.findMemberOwner(l->unqualified(), name);
    if (owner != l->unqualified()) return "a unary operator over a class's object its base declares, whose conversion the replay lays a slot for";
    if (f.access != Access::Public || f.isVirtual || f.isStaticMember || f.refThis != RefQual::None)
        return "a unary operator over a class's object whose member operator is other than public, non-virtual and unqualified";
    std::vector<const Type *> params(1, p_.types_.pointerTo(f.constThis ? p_.types_.withConst(owner) : owner));
    params.insert(params.end(), f.params.begin(), f.params.end());     // a postfix's int, which the lowering passes as 0
    (*calls)[id.v] = chosen, (*members)[id.v] = p_.types_.functionType(f.returns, params, f.variadic);
    return std::string();
}

// R5 (m8r5e67): a Binary with an operand boundUnary picks a class lvalue for (`*i == *j`, __tree_equal's pair) and a function
// template of its name that deduces for the operands: DeducedCall, the operands typed for requestCall; else empty.
std::string Templates::derefDeduced(syntax::NodeId id, const Substituted &s, bool classBound) {
    const syntax::Tree &st = p_.syntaxTree_;
    const std::map<std::string, std::vector<TemplateDecl> >::const_iterator t = fnTemplates_.find("operator" + st.text(id));
    if (st.node(id).count != 2 || t == fnTemplates_.end()) return std::string();
    std::vector<const Type *> argTypes;
    std::vector<const Type *> derefs(2);
    bool deref = false;
    for (std::uint32_t c = 0; c < 2; c++) {
        const syntax::NodeId o = st.child(id, c);
        operandTypes_.erase(o.v);
        bool unnamed = false;
        const Type *u = boundObjectType(o, s, classBound, &unnamed);
        std::map<std::uint32_t, std::size_t> calls;
        std::map<std::uint32_t, const Type *> members;
        if (u == nullptr && st.node(o).kind == syntax::Kind::Unary && st.text(o) == "*" && st.node(o).count == 1 &&
            boundObject(st.child(o, 0), s, classBound) && boundUnary(o, s, classBound, &calls, &members).empty() && calls.count(o.v) != 0) {
            const Type *r = p_.lookup_.functions_[calls[o.v]].returns;
            u = r->isReference() && !r->isRValueReference() && r->referent()->unqualified()->isStructOrUnion() ? r->referent() : nullptr;
            deref = deref || u != nullptr;
            derefs[c] = u;
        }
        if (u == nullptr || !u->unqualified()->isComplete()) return std::string();
        argTypes.push_back(p_.types_.referenceTo(u));
    }
    for (std::size_t k = 0; deref && k < t->second.size(); k++) {
        std::vector<const Type *> binding;
        std::vector<long long> values;
        Packs packs;
        std::string ignored;
        if (!deduceTemplateArguments(t->second[k], argTypes, &binding, &values, &packs, &ignored)) continue;
        for (std::uint32_t c = 0; c < 2; c++) if (derefs[c] != nullptr) operandTypes_[st.child(id, c).v] = derefs[c];     // requestCall's operands
        return DeducedCall;
    }
    return std::string();
}

// A Binary's two operands as references to boundObject's complete classes (the parser's deductionArgType of an lvalue); beside
// one, a local of a scalar type by name (`a == b`, b a `const C *`), as callArgTypes types a local.
std::string Templates::operatorOperands(syntax::NodeId id, const Substituted &s, bool classBound, std::vector<const Type *> *argTypes,
                                        bool *prvalue, bool *leftPrvalue) {
    const syntax::Tree &st = p_.syntaxTree_;
    bool unnamed = false;
    const Type *l = st.node(id).count == 2 ? boundObjectType(st.child(id, 0), s, classBound, &unnamed) : nullptr;
    const Type *r = st.node(id).count == 2 ? boundObjectType(st.child(id, 1), s, classBound, &unnamed) : nullptr;
    for (std::uint32_t c = 0; c < st.node(id).count && c < 2; c++)
        if (operandTypes_.count(st.child(id, c).v) != 0) (c == 0 ? l : r) = operandTypes_.at(st.child(id, c).v);
    if (l == nullptr && st.node(id).count == 2) l = fixedLvalueClass(st.child(id, 0));     // [temp.nondep]: `live != blk.in`
    if (r == nullptr && st.node(id).count == 2) r = fixedLvalueClass(st.child(id, 1));
    if (l == nullptr && st.node(id).count == 2) l = memberOperand(st.child(id, 0), s);
    if (r == nullptr && st.node(id).count == 2) r = memberOperand(st.child(id, 1), s);
    // step 16: `it != c.end()` - on the right, a prvalue of the left's class, which binds only a const reference (made const here)
    const Type *pr = prvalue != nullptr && l != nullptr && r == nullptr ? classPrvalue(st.child(id, 1), s) : nullptr;
    if (pr != nullptr && pr == l->unqualified()) r = p_.types_.withConst(pr), *prvalue = true;
    // `at != t_.end()`: a prvalue of another class the left's `C(const D &)` converts, its temporary the operand's (m8r5e82's record)
    if (pr != nullptr && r == nullptr && l->unqualified()->isStructOrUnion() && l->unqualified()->isComplete()) {
        const Type *c = l->unqualified();
        const Signature *f = nullptr;
        const std::string why = c->hasDestructor() ? std::string("a binary operator over a class's object and a prvalue converted to a class with a destructor")
                                                   : prvalueConverted(c, pr, id, "a binary operator over a class's object and a prvalue of another class", &f);
        if (!why.empty()) return why;
        syntax::NodeId right = st.child(id, 1);
        while (st.node(right).kind == syntax::Kind::Paren && st.node(right).count == 1) right = st.child(right, 0);
        const std::size_t best = static_cast<std::size_t>(f - &p_.lookup_.functions_[0]);
        (*returnsConverted_)[right.v] = std::make_pair(best, temporarySignature(best));
        r = p_.types_.withConst(c), *prvalue = true;
    }
    // `c.find(k) == c.end()`: two prvalues of one class, each made const the same way
    const Type *both = leftPrvalue != nullptr && l == nullptr && r == nullptr ? prvaluePair(id, s) : nullptr;
    if (both != nullptr) l = r = p_.types_.withConst(both), *prvalue = *leftPrvalue = true;
    for (std::uint32_t c = 0; c < 2 && st.node(id).count == 2; c++)
        if ((c == 0 ? l : r) == nullptr) (c == 0 ? l : r) = pointedClass(st.child(id, c), s);     // `*from`, from bound to a class's pointer
    if ((l == nullptr) != (r == nullptr)) {
        const syntax::NodeId o = st.child(id, l == nullptr ? 0 : 1);
        const Type *a = scalarLocal(o, s);
        (l == nullptr ? l : r) = a != nullptr ? a : arrayLocal(o, s);
    }
    if (l == nullptr || r == nullptr || !l->unqualified()->isComplete() || !r->unqualified()->isComplete())
        return "a binary operator over a class's object other than of two class lvalues by name, `*p` or `p[i]`";
    argTypes->push_back(p_.types_.referenceTo(l)), argTypes->push_back(p_.types_.referenceTo(r));
    return std::string();
}

// A call the read resolved, or `c.end()` on a bound class whose read type stays dependent, by boundMemberCall's choice under the
// binding - returning by value a complete class with no destructor; else null.
const Type *Templates::classPrvalue(syntax::NodeId id, const Substituted &s) {
    const syntax::Tree &st = p_.syntaxTree_;
    while (st.node(id).kind == syntax::Kind::Paren && st.node(id).count == 1) id = st.child(id, 0);
    if (st.node(id).kind != syntax::Kind::Call || st.node(id).count == 0) return nullptr;
    const std::unordered_map<std::uint32_t, Parser::Resolved>::const_iterator r = p_.resolutions_.find(id.v);
    const syntax::NodeId callee = st.child(id, 0);
    const Type *f = nullptr;
    std::size_t chosen = 0;
    if (r != p_.resolutions_.end() && r->second.what == Parser::Resolved::Call && r->second.type != nullptr && r->second.type->isFunction())
        f = substitute(s, r->second.type).type;
    if ((f == nullptr || !f->isFunction() || p_.dependentType(f->returns())) && st.node(callee).kind == syntax::Kind::Member &&
        boundObjectClass(callee, s) != nullptr && !boundMemberCall(id, s, std::map<std::uint32_t, std::size_t>(), &chosen, &f).empty())
        f = nullptr;
    const Type *ret = f != nullptr && f->isFunction() && !p_.dependentType(f->returns()) ? f->returns() : nullptr;
    const Type *over = ret == nullptr && st.node(callee).kind == syntax::Kind::Member && needing_ != nullptr ? overReadObject(callee, s) : nullptr;
    if (over != nullptr && memberCallOn(id, s, std::map<std::uint32_t, std::size_t>(), over, st.text(callee).substr(1), &chosen, &f).empty())
        ret = p_.lookup_.functions_[chosen].returns;     // `a.base()`, `a` of a class the read named over its parameter
    if (ret == nullptr || ret->isReference() || !ret->unqualified()->isStructOrUnion() || !ret->unqualified()->isComplete()) return nullptr;
    return ret->unqualified()->hasDestructor() ? nullptr : ret->unqualified();
}

// A Binary of two classPrvalue operands of one class: that class; else null.
const Type *Templates::prvaluePair(syntax::NodeId id, const Substituted &s) {
    const syntax::Tree &st = p_.syntaxTree_;
    if (st.node(id).kind != syntax::Kind::Binary || st.node(id).count != 2) return nullptr;
    const Type *l = classPrvalue(st.child(id, 0), s);
    return l != nullptr && classPrvalue(st.child(id, 1), s) == l ? l : nullptr;
}

// chooseOperator's pick for two lvalues (the right a prvalue where `rightPrvalue`), taking `const`-fitting references to their own
// classes and returning a scalar or void; a function template's specialization only where `requested` made it (requestCall).
std::string Templates::operatorChosen(const std::string &name, const Type *l, const Type *r, bool requested, std::size_t *chosen, bool *member,
                                      bool rightPrvalue, bool leftPrvalue, bool selfRef) {
    RankedArgument a, b;
    a.type = TypeTable::id(l), b.type = TypeTable::id(r);
    a.lvalue = !leftPrvalue, b.lvalue = !rightPrvalue;
    a.constructs = AskedConstructs(this, l, a, true, nullptr);
    b.constructs = AskedConstructs(this, r, b, true, nullptr);
    std::string ambiguous;
    const OperatorChoice choice = p_.overload_.chooseOperator(name, a, !leftPrvalue, &b, chosen, &ambiguous);
    if (choice == OperatorChoice::None || !ambiguous.empty()) return "a binary operator over a class's object no one operator answers, which the replay refuses";
    const Signature &f = p_.lookup_.functions_[*chosen];
    *member = choice == OperatorChoice::Member;
    bool exact = f.params.size() == (*member ? 1u : 2u) && !f.variadic && !f.deleted && (requested || !f.fromTemplate) &&
                 (f.returns->isVoid() || f.returns->isScalar() ||
                  (requested && !*member && f.returns->isStructOrUnion() && !f.returns->hasDestructor() && !f.returns->nonTrivialCopy()) ||     // its slot layFrame's 'O'
                  (selfRef && *member && f.returns->isReference() && !f.returns->isRValueReference() && f.returns->referent()->unqualified() == l->unqualified()));
    for (std::size_t q = 0; exact && q < f.params.size(); q++) {
        const Type *o = *member ? r : q == 0 ? l : r;
        if (scalarArray(o->unqualified())) { exact = !f.params[q]->isReference() && f.params[q]->unqualified() == p_.types_.pointerTo(o->pointee()); continue; }     // decayed
        if (!o->isStructOrUnion()) { exact = !f.params[q]->isReference() && f.params[q]->unqualified() == o->unqualified(); continue; }     // by value
        exact = f.params[q]->isReference() && !f.params[q]->isRValueReference() && f.params[q]->referent()->unqualified() == o->unqualified() &&
                (f.params[q]->referent()->isConst() || !o->isConst());
    }
    if (!exact) return "a binary operator over a class's object whose operator takes other than references to its operands' classes or returns a class";
    return requested && *member ? "a binary operator over a class's object a template deduces for whose member operator answers" : std::string();
}

// `(T)e`, `T(e)` or a named cast but dynamic_cast to an arithmetic type, void or a pointer, its record the read's under the
// binding (castRecord), over an operand typed to match: the conversion the lowering makes of any cast ([expr.cast]/4).
std::string Templates::valueCast(syntax::NodeId id, const Substituted &s, const std::map<std::uint32_t, std::size_t> *calls) {
    const syntax::Tree &st = p_.syntaxTree_;
    const std::string &t = st.text(id);
    const Type *read = p_.castTypes_.at(id.v), *to = need(s, read).type;
    const bool named = (t.compare(0, 12, "static_cast<") == 0 || t.compare(0, 11, "const_cast<") == 0 ||
                        t.compare(0, 17, "reinterpret_cast<") == 0) && t.find('&') == std::string::npos;
    if (st.node(id).count == 0 && valueInitScalar(id, to) != nullptr) return std::string();     // R5-b: `T()`, its zero (Typer::record)
    if (st.node(id).count == 0 && to != nullptr && !p_.dependentType(to) && to->isStructOrUnion())
        return "a value-initialised class `T()`, whose temporary the made body does not build";
    if (st.node(id).count == 0 || !(named || t == read->describe()))
        return "a cast other than a static_cast to a reference, which the read records no type for";
    const bool pointer = to != nullptr && !p_.dependentType(to) && to->isPointer();
    if (!pointer && (to == nullptr || p_.dependentType(to) || !(to->isVoid() || to->isArithmetic())))
        return "a cast to a type other than an arithmetic type or void under the binding, which the replay converts";
    if (st.node(id).count != 1) return "a cast other than a static_cast to a reference, which the read records no type for";
    Bound under;
    under.s = s;
    if (calls != nullptr) under.calls = *calls;
    if (enumeratorsHeld_ != nullptr) under.enumerators = *enumeratorsHeld_;
    bound_[" operand"] = under;
    const Type *v = p_.types_.type(Typer(p_).typeUnder(st.child(id, 0), " operand"));
    bound_.erase(" operand");
    if (v != nullptr && v->isReference()) v = v->referent();
    syntax::NodeId o = st.child(id, 0);
    while (st.node(o).kind == syntax::Kind::Paren && st.node(o).count == 1) o = st.child(o, 0);
    // `(T *)f(n)` or `(int)a.size()`: the walk reaches the cast before it chooses the call, so it is asked again over the chosen calls (castsAfter).
    bool callIn = false;     // `(long)(f(n) * k)`: a call beneath it, as unchosen as the cast's own
    for (std::vector<syntax::NodeId> work(1, o); !work.empty() && !callIn; ) {
        const syntax::NodeId w = work.back();
        work.pop_back();
        callIn = st.node(w).kind == syntax::Kind::Call;
        for (std::uint32_t c = 0; c < st.node(w).count; c++) work.push_back(st.child(w, c));
    }
    if (calls == nullptr && castsHeld_ != nullptr && callIn && (v == nullptr || p_.dependentType(v))) {
        castsHeld_->push_back(id.v);
        return std::string();
    }
    if (pointer && recordsOperand(id, v, to) && !to->pointee()->unqualified()->isFunction()) return std::string();
    if (pointer) return pointerCast(v, to, t.compare(0, 12, "static_cast<") == 0);
    if (v != nullptr && v->isStructOrUnion() && convertsHeld_ != nullptr) return classCast(v, to, st.child(id, 0));
    if (v == nullptr || !v->isScalar() || v->isMemberPointer())     // `(void)p`, `(int)e` of an enumeration, `(bool)p`
        return "a cast over an operand the typed tree does not type a scalar, which the replay converts";
    // m8r5e48: `(long)(to - from)` with ptrdiff_t long - a prvalue the replay keeps as its operand, the lowering converts to itself.
    const std::map<std::uint32_t, std::size_t>::const_iterator byValue = calls != nullptr && st.node(o).kind == syntax::Kind::Call ? calls->find(o.v) : std::map<std::uint32_t, std::size_t>::const_iterator();
    const bool prvalueCall = calls != nullptr && st.node(o).kind == syntax::Kind::Call && byValue != calls->end() &&
                             !p_.lookup_.functions_[byValue->second].returns->isReference();     // `static_cast<intmax_t>(d.count())`
    if (v->unqualified() == to->unqualified() && !((st.node(o).kind == syntax::Kind::Binary || prvalueCall) && !v->isPointer()) &&
        !recordsOperand(id, v, to))
        return "a cast to its operand's own type, which the replay records as its operand";
    return std::string();
}

// A cast to its operand's own type, which the replay's no-op conversion hands its operand's record: made with that record
// (Typer::record) over an operand other than a call or a binary operator, whose records the replay keeps apart.
bool Templates::recordsOperand(syntax::NodeId cast, const Type *v, const Type *to) const {
    const syntax::Tree &st = p_.syntaxTree_;
    if (v == nullptr || to == nullptr || to->isReference() || st.node(cast).count != 1) return false;
    if (v->isReference()) v = v->referent();
    syntax::NodeId o = st.child(cast, 0);
    while (st.node(o).kind == syntax::Kind::Paren && st.node(o).count == 1) o = st.child(o, 0);
    return v->unqualified() == to->unqualified() && st.node(o).kind != syntax::Kind::Call && st.node(o).kind != syntax::Kind::Binary;
}

// m8r5k29: `(bool)a` over a class lvalue, made by the conversion function the parser's convertNode chooses ([class.conv.fct]),
// declared in a's own class, public, non-virtual and giving `to` itself - what the lowering's convertedCast calls.
std::string Templates::classCast(const Type *v, const Type *to, syntax::NodeId operand) {
    if (p_.syntaxTree_.node(operand).kind != syntax::Kind::Name || to->isVoid())
        return "a cast over a class operand other than a name, or to void, which the replay converts";
    const Signature *f = p_.conversionFunction(v, to, true);
    if (f == nullptr || f->owner != v->unqualified()->tag() || f->access != Access::Public || f->isVirtual || f->deleted ||
        f->refThis != RefQual::None || f->returns->isReference() || f->returns->unqualified() != to->unqualified() || (v->isConst() && !f->constThis))
        return "a cast over a class operand whose conversion function is other than its own class's public one giving the type, which the replay converts";
    const Type *owner = v->unqualified();
    const std::vector<const Type *> self(1, p_.types_.pointerTo(f->constThis ? p_.types_.withConst(owner) : owner));
    (*convertsHeld_)[operand.v] = std::make_pair(static_cast<std::size_t>(f - &p_.lookup_.functions_[0]), p_.types_.functionType(f->returns, self, false));
    return std::string();
}

// m8r5k37: `!a` over a class lvalue name, contextually converted to bool ([conv]/4) by classCast's conversion function.
std::string Templates::notConverted(syntax::NodeId id, const Substituted &s) {
    const syntax::NodeId o = p_.syntaxTree_.child(id, 0);
    const std::unordered_map<std::uint32_t, Parser::Resolved>::const_iterator r = p_.resolutions_.find(o.v);
    const Type *v = r != p_.resolutions_.end() && r->second.type != nullptr ? need(s, r->second.type).type : nullptr;     // made at need
    if (v != nullptr && v->isReference()) v = v->referent();
    if (v == nullptr || p_.dependentType(v) || !v->unqualified()->isStructOrUnion() || !v->unqualified()->isComplete() || convertsHeld_ == nullptr)
        return "a `!` over a class operand the binding does not type complete, which the replay converts";
    return classCast(v, p_.types_.get(Kind::Bool), o);
}

// R5-h: a cast to a pointer from a pointer, neither pointee a class or both one class - the same address, which the
// lowering's convert makes; and a static_cast from a base to its class, which toBase steps back by the base's offset.
std::string Templates::pointerCast(const Type *v, const Type *to, bool stat) const {
    if (v == nullptr || !v->isPointer())
        return "a cast to a pointer from what the typed tree does not type a pointer, which the replay converts";
    const Type *a = v->pointee()->unqualified(), *b = to->pointee()->unqualified();
    if (a->isFunction() || b->isFunction()) return "a cast between pointers to functions, which the replay converts";
    bool viaVirtual = false;
    if (stat && downcastBy(v, to, &viaVirtual) >= 0) {
        if (v->pointee()->isConst() && !to->pointee()->isConst()) return "a static_cast down that takes const off, which the replay refuses";
        return std::string();
    }
    if (viaVirtual) return "a static_cast down from a virtual base, which the replay refuses";
    if ((a->isStructOrUnion() || b->isStructOrUnion()) && a != b && !a->isVoid() && !b->isVoid())
        return "a cast between pointers to classes apart, which the replay steps to a base or back";
    if (v->unqualified() == to->unqualified())
        return "a cast to its operand's own type, which the replay records as its operand";
    return std::string();
}

// [expr.static.cast]/11: the offset of `v`'s pointee class in `to`'s, a base of it the parser's static_cast steps back
// from (downcastOffset), or -1 - `viaVirtual` set where the way down is through a virtual base.
int Templates::downcastBy(const Type *v, const Type *to, bool *viaVirtual) const {
    if (!v->isPointer() || !to->isPointer()) return -1;
    const Type *a = v->pointee()->unqualified(), *b = to->pointee()->unqualified();
    if (!a->isStructOrUnion() || !b->isStructOrUnion() || a == b) return -1;
    return p_.downcastOffset(to->pointee(), v->pointee(), viaVirtual);
}

// `o.m` or `p->m`: its object a name of a bound class (`.`) or of a pointer to one (`->`), or `*p` or `p[i]` of such a
// pointer - that class as the object has it, cv-qualified; else null.
const Type *Templates::boundObjectClass(syntax::NodeId member, const Substituted &s) const {
    const syntax::Tree &st = p_.syntaxTree_;
    const bool arrow = st.text(member).compare(0, 2, "->") == 0;
    if (st.node(member).count != 1) return nullptr;
    syntax::NodeId o = st.child(member, 0);
    while (st.node(o).kind == syntax::Kind::Paren && st.node(o).count == 1) o = st.child(o, 0);
    const syntax::Node on = st.node(o);
    const bool element = on.count >= 1 && (on.kind == syntax::Kind::Subscript || (on.kind == syntax::Kind::Unary && st.text(o) == "*"));
    const syntax::NodeId named = element ? st.child(o, 0) : o;
    const std::unordered_map<std::uint32_t, Parser::Resolved>::const_iterator r = p_.resolutions_.find(named.v);
    const Type *c = st.node(named).kind == syntax::Kind::Name && r != p_.resolutions_.end() && r->second.type != nullptr
                    ? substitute(s, r->second.type).type : nullptr;
    if (c != nullptr && c->isReference()) c = c->referent();
    if (c != nullptr && element) c = c->isPointer() || c->isArray() ? c->pointee() : nullptr;     // R5-b: an array's too, `p[i]->m`
    if (c != nullptr && arrow) c = c->isPointer() ? c->pointee() : nullptr;
    for (std::size_t q = 0; c != nullptr && q < s.to.size(); q++)
        if (c->unqualified() == boundTo(s.to[q])) return c;
    return nullptr;
}

// An lvalue of a class no binding changes: a name the read typed so, or `o.m` of such a member, `o` an lvalue - its type, cv kept.
const Type *Templates::fixedLvalueClass(syntax::NodeId id) {
    const syntax::Tree &st = p_.syntaxTree_;
    while (st.node(id).kind == syntax::Kind::Paren && st.node(id).count == 1) id = st.child(id, 0);
    const syntax::Kind k = st.node(id).kind;
    const std::unordered_map<std::uint32_t, Parser::Resolved>::const_iterator r = p_.resolutions_.find(id.v);
    if (k == syntax::Kind::Subscript && r != p_.resolutions_.end() && r->second.what == Parser::Resolved::Call && !r->second.symbol.empty()) {     // `effects[k]`
        const Type *e = r->second.type != nullptr && r->second.type->isFunction() ? r->second.type->returns() : r->second.type;
        if (e == nullptr || !e->isReference() || e->isRValueReference() || p_.dependentType(e) || overRead(e)) return nullptr;
        const Type *u = e->referent()->unqualified();
        return u->isStructOrUnion() && u->kind() != Kind::Union && u->isComplete() ? e->referent() : nullptr;
    }
    if ((k != syntax::Kind::Name && k != syntax::Kind::Member) || r == p_.resolutions_.end() || r->second.type == nullptr ||
        p_.dependentType(r->second.type) || overRead(r->second.type) ||
        (r->second.what != Parser::Resolved::Local && r->second.what != Parser::Resolved::Member))
        return nullptr;
    if (k == syntax::Kind::Member && argumentCategory(st, id) != 1 && objectCategory(id) != 1) return nullptr;
    const Type *t = r->second.type->isReference() && !r->second.type->isRValueReference() ? r->second.type->referent() : r->second.type;
    const Type *u = t->unqualified();
    return !t->isReference() && u->isStructOrUnion() && u->kind() != Kind::Union && u->isComplete() ? t : nullptr;
}

// A throw's copy into the exception object, the read's: its constructor's index; npos - 1 for a copy of bytes; npos for none.
std::size_t Templates::thrownCopy(syntax::NodeId id) const {
    const std::size_t none = Parser::PendingBody::npos();
    const Parser::MemberBuilt *b = p_.throwCopy(p_.syntaxTree_.node(id).loc);
    if (b == nullptr) {
        const auto r = p_.resolutions_.find(p_.syntaxTree_.child(id, 0).v);     // no record: a class copied as bytes, or a scalar
        const Type *t = r != p_.resolutions_.end() ? r->second.type : nullptr;
        const Type *u = t == nullptr ? nullptr : (t->isReference() ? t->referent() : t)->unqualified();
        return u != nullptr && !p_.dependentType(u) && (!u->isStructOrUnion() || (!u->nonTrivialCopy() && !u->polymorphic())) ? none - 1 : none;
    }
    for (std::size_t q = 0; !b->symbol.empty() && q < p_.lookup_.functions_.size(); q++)
        if (p_.lookup_.functions_[q].symbol == b->symbol) return q;
    return none;
}

// Microsoft's ThrowInfo for a made body's throw, which the replay's read finishes in the unit (Parser::microsoftThrow); what keeps it
// from one, or nothing.
std::string Templates::thrownInfo(syntax::NodeId id) {
    if (!p_.target_.microsoftNames()) return std::string();
    const auto r = p_.resolutions_.find(p_.syntaxTree_.child(id, 0).v);
    const Type *t = r != p_.resolutions_.end() ? r->second.type : nullptr;
    if (t == nullptr || t->isReference() || t->isArray() || t->isFunction()) return "its operand's type not the read's own";
    MicrosoftThrow names;
    std::string why;
    if (!microsoftThrowNames(t->unqualified(), t->unqualified()->size(p_.target_), &names, &why)) return "its type has no ThrowInfo: " + why;
    Program *const was = p_.current_;
    if (p_.unit_ != nullptr) p_.current_ = p_.unit_;
    p_.finishMicrosoftThrow(names, true);
    p_.current_ = was;
    return std::string();
}

// `E(a)` the read built as a temporary of a class no binding changes, over arguments none of which is dependent: its constructor's
// index; else npos.
std::size_t Templates::fixedTemporary(syntax::NodeId call) const {
    const syntax::Tree &st = p_.syntaxTree_;
    const std::size_t none = Parser::PendingBody::npos();
    if (st.node(call).count == 0) return none;
    for (std::uint32_t c = 0; c < st.node(call).count; c++)
        if ((st.node(st.child(call, c)).marks & (syntax::TypeDependent | syntax::DependentName)) != 0) return none;
    const auto r = p_.resolutions_.find(call.v);
    const auto t = p_.resolutions_.find(st.child(call, 0).v);
    const auto b = p_.temporaryBuilt_.find(call.v);
    if (r == p_.resolutions_.end() || r->second.what != Parser::Resolved::Temporary || t == p_.resolutions_.end() ||
        t->second.what != Parser::Resolved::TypeName || t->second.type == nullptr || p_.dependentType(t->second.type) || overRead(t->second.type) ||
        b == p_.temporaryBuilt_.end() || b->second.symbol.empty() || b->second.signature == nullptr)
        return none;
    for (std::size_t q = 0; q < p_.lookup_.functions_.size(); q++) {
        const Signature &f = p_.lookup_.functions_[q];
        if (f.symbol == b->second.symbol) return f.access == Access::Public && !f.deleted && !f.variadic && f.owner == t->second.type->tag() ? q : none;
    }
    return none;
}

// `C::f(a)` the read resolved to a public static member function of a class no binding changes, over arguments none of which
// is dependent: that function's index; else npos.
std::size_t Templates::fixedStaticCall(syntax::NodeId call) const {
    const syntax::Tree &st = p_.syntaxTree_;
    const std::size_t none = Parser::PendingBody::npos();
    if (st.node(call).count == 0 || st.node(st.child(call, 0)).kind != syntax::Kind::Name) return none;
    for (std::uint32_t c = 0; c < st.node(call).count; c++)
        if ((st.node(st.child(call, c)).marks & (syntax::TypeDependent | syntax::DependentName)) != 0) return none;
    const std::string &written = st.text(st.child(call, 0));
    const std::unordered_map<std::uint32_t, Parser::Resolved>::const_iterator r = p_.resolutions_.find(call.v);
    if (written.find('<') != std::string::npos || written.rfind("::") == std::string::npos || r == p_.resolutions_.end() ||
        r->second.what != Parser::Resolved::Call || r->second.hasThis || r->second.indirect || r->second.symbol.empty() ||
        r->second.type == nullptr || p_.dependentType(r->second.type))
        return none;
    for (std::size_t q = 0; q < p_.lookup_.functions_.size(); q++) {
        const Signature &f = p_.lookup_.functions_[q];
        if (f.symbol == r->second.symbol) return f.isStaticMember && f.access == Access::Public && !f.deleted && !f.variadic ? q : none;
    }
    return none;
}

// `o.m` or `p->m`: `o` a name whose read type is a class, or a pointer to one, that no binding changes - that class, cv kept.
const Type *Templates::fixedObjectClass(syntax::NodeId member) const {
    const syntax::Tree &st = p_.syntaxTree_;
    if (st.node(member).count != 1) return nullptr;
    syntax::NodeId o = st.child(member, 0);
    while (st.node(o).kind == syntax::Kind::Paren && st.node(o).count == 1) o = st.child(o, 0);
    const std::unordered_map<std::uint32_t, Parser::Resolved>::const_iterator r = p_.resolutions_.find(o.v);
    if (st.node(o).kind != syntax::Kind::Name || r == p_.resolutions_.end() || r->second.type == nullptr || p_.dependentType(r->second.type) ||
        overRead(r->second.type))
        return nullptr;
    const Type *c = r->second.type->isReference() ? r->second.type->referent() : r->second.type;
    const bool arrow = st.text(member).compare(0, 2, "->") == 0;
    if (arrow && !c->isPointer()) {     // `q->f()`, q's operator-> hops as the read chose them ([over.ref])
        const std::unordered_map<std::uint32_t, std::vector<std::uint32_t> >::const_iterator a = p_.arrowCalls_.find(o.v);
        const Parser::Resolved *last = a != p_.arrowCalls_.end() && !a->second.empty() && a->second.back() < p_.resolvedTable_.size()
                                       ? &p_.resolvedTable_[a->second.back()] : nullptr;
        c = last != nullptr && last->what == Parser::Resolved::Call && last->type != nullptr && last->type->isFunction() ? last->type->returns() : nullptr;
    }
    if (arrow && c != nullptr) c = c->isPointer() ? c->pointee() : nullptr;
    const Type *u = c != nullptr ? c->unqualified() : nullptr;
    return u != nullptr && u->isStructOrUnion() && u->kind() != Kind::Union && u->isComplete() ? c : nullptr;
}

// R5 (m8r5e40): `a.f` - `a` a parameter or local whose read type names a class over the parameters (`const basic_string<C> &`),
// that class made at first need as boundObjectType makes it, cv kept; else null. `a[i]`'s `a` alike (m8r5e64).
const Type *Templates::overReadObject(syntax::NodeId member, const Substituted &s) {
    const syntax::Tree &st = p_.syntaxTree_;
    const bool element = st.node(member).kind == syntax::Kind::Subscript && st.node(member).count == 2;
    if (!element && (st.node(member).count != 1 || st.text(member).compare(0, 1, ".") != 0)) return nullptr;
    syntax::NodeId o = st.child(member, 0);
    while (st.node(o).kind == syntax::Kind::Paren && st.node(o).count == 1) o = st.child(o, 0);
    const std::unordered_map<std::uint32_t, Parser::Resolved>::const_iterator r = p_.resolutions_.find(o.v);
    if (st.node(o).kind != syntax::Kind::Name || r == p_.resolutions_.end() || r->second.what != Parser::Resolved::Local ||
        r->second.type == nullptr || !overRead(r->second.type))     // a member template's read id over its own parameter is no dependent type
        return nullptr;
    const Type *t = need(s, r->second.type).type;
    if (t != nullptr && t->isReference()) t = t->referent();
    return t != nullptr && !p_.dependentType(t) && t->unqualified()->isStructOrUnion() && t->unqualified()->isComplete() ? t : nullptr;
}

// R5-b: `o.b.m`, `o.p->m` or `o.v[i].m` - its object `inner` a data member of a bound class reached as substShape's Member
// case reaches one, of a class, a pointer to one or an array of one: that class as the object has it ([expr.ref]/4's cv).
const Type *Templates::memberObjectClass(syntax::NodeId member, const Substituted &s, syntax::NodeId *inner) const {
    const syntax::Tree &st = p_.syntaxTree_;
    const bool arrow = st.text(member).compare(0, 2, "->") == 0;
    if (st.node(member).count != 1) return nullptr;
    syntax::NodeId o = st.child(member, 0);
    while (st.node(o).kind == syntax::Kind::Paren && st.node(o).count == 1) o = st.child(o, 0);
    const bool element = !arrow && st.node(o).kind == syntax::Kind::Subscript && st.node(o).count == 2;
    *inner = element ? st.child(o, 0) : o;
    if (st.node(*inner).kind != syntax::Kind::Member || p_.resolutions_.count(inner->v) != 0) return nullptr;
    syntax::NodeId deeper;
    const Type *k = boundObjectClass(*inner, s);
    if (k == nullptr) k = thisObjectClass(*inner, s);
    if (k == nullptr) k = memberObjectClass(*inner, s, &deeper);
    const std::string &t = st.text(*inner);
    const std::string name = t.size() > 1 ? t.substr(t.compare(0, 2, "->") == 0 ? 2 : 1) : std::string();
    if (k == nullptr || name.empty() || name.find_first_of(":~< ") != std::string::npos) return nullptr;
    const Member *m = k->unqualified()->findMember(name);
    if (m == nullptr || m->type == nullptr || m->type->isReference() || m->isBitField() || m->isVolatile) return nullptr;
    const Type *c = m->type;
    if (arrow || element) c = c->isPointer() || c->isArray() ? c->pointee() : nullptr;
    if (c == nullptr || !c->unqualified()->isStructOrUnion()) return nullptr;
    const bool own = !arrow && !(element && m->type->isPointer());     // the object's own subobject: its cv is the object's
    return own && k->isConst() && !m->isMutable ? p_.types_.withConst(c) : c;
}

// R5-d step 12: `o.p[i]`, `*o.p` or `this->p[i]` - the complete class a data member of a bound object points to, its cv the
// pointee's; else null. An array member stays the Member case's (substShape: an array of a class would be copied).
const Type *Templates::memberElement(syntax::NodeId member, const Substituted &s) const {
    const syntax::Tree &st = p_.syntaxTree_;
    if (st.node(member).kind != syntax::Kind::Member || p_.resolutions_.count(member.v) != 0) return nullptr;
    syntax::NodeId deeper;
    const Type *k = boundObjectClass(member, s);
    if (k == nullptr) k = thisObjectClass(member, s);
    if (k == nullptr) k = memberObjectClass(member, s, &deeper);
    const std::string &t = st.text(member);
    const std::string name = t.size() > 1 ? t.substr(t.compare(0, 2, "->") == 0 ? 2 : 1) : std::string();
    if (k == nullptr || name.empty() || name.find_first_of(":~< ") != std::string::npos) return nullptr;
    const Member *m = k->unqualified()->findMember(name);
    if (m == nullptr || m->type == nullptr || m->type->isReference() || m->isBitField() || m->isVolatile) return nullptr;
    if (m->type->isArray()) return m->type->pointee()->isScalar() ? m->type->pointee() : nullptr;     // step 12b: a scalar's
    const Type *c = m->type->isPointer() ? m->type->pointee() : nullptr;
    return c != nullptr && (c->isScalar() || (c->unqualified()->isStructOrUnion() && c->unqualified()->isComplete())) ? c : nullptr;
}

// `m.f`, `m->f` or `v[i].m.f`: its object a data member access the read resolved (through implicit this or another access),
// of a complete class (`->`: a pointer to one) under the binding, cv as the read's record has it ([expr.ref]/4); else null.
const Type *Templates::heldMemberObject(syntax::NodeId member, const Substituted &s) const {
    const syntax::Tree &st = p_.syntaxTree_;
    if (st.node(member).kind != syntax::Kind::Member || st.node(member).count != 1) return nullptr;
    const bool arrow = st.text(member).compare(0, 2, "->") == 0;
    syntax::NodeId o = st.child(member, 0);
    while (st.node(o).kind == syntax::Kind::Paren && st.node(o).count == 1) o = st.child(o, 0);
    const std::unordered_map<std::uint32_t, Parser::Resolved>::const_iterator r = p_.resolutions_.find(o.v);
    const Type *bound = r == p_.resolutions_.end() && st.node(o).kind == syntax::Kind::Member ? boundObjectClass(o, s) : nullptr;
    const std::string &named = st.text(o);
    const Member *m = bound != nullptr ? bound->unqualified()->findMember(named.substr(named.compare(0, 2, "->") == 0 ? 2 : 1)) : nullptr;
    if (m == nullptr && ((st.node(o).kind != syntax::Kind::Name && st.node(o).kind != syntax::Kind::Member) || r == p_.resolutions_.end() ||
                         r->second.what != Parser::Resolved::Member || r->second.type == nullptr))
        return nullptr;
    if (m != nullptr && (m->ambiguous || m->access != Access::Public || m->type->isReference())) return nullptr;
    // `e.dir.begins()`: a bound object's data member, const through a const object unless mutable ([expr.ref]/4.2)
    const Type *c = m != nullptr ? (bound->isConst() && !m->isMutable ? p_.types_.withConst(m->type) : m->type) : substitute(s, r->second.type).type;
    if (c != nullptr && c->isReference()) c = c->referent();
    if (c != nullptr && arrow) c = c->isPointer() ? c->pointee() : nullptr;
    if (c == nullptr || p_.dependentType(c)) return nullptr;
    const Type *u = c->unqualified();
    return u->isStructOrUnion() && u->kind() != Kind::Union && u->isComplete() ? c : nullptr;
}

// R5-b: `this->m` or `(*this).m` - the class `this` points to under the binding, cv as the member function's, when it is one
// bound (a member door's own class stands last in `s`, readStands); else null.
const Type *Templates::thisObjectClass(syntax::NodeId member, const Substituted &s) const {
    const syntax::Tree &st = p_.syntaxTree_;
    const bool arrow = st.text(member).compare(0, 2, "->") == 0;
    if (st.node(member).count != 1) return nullptr;
    syntax::NodeId o = st.child(member, 0);
    while (st.node(o).kind == syntax::Kind::Paren && st.node(o).count == 1) o = st.child(o, 0);
    const bool deref = !arrow && st.node(o).kind == syntax::Kind::Unary && st.text(o) == "*" && st.node(o).count == 1;
    if (deref) o = st.child(o, 0);
    return arrow || deref ? thisClass(o, s) : nullptr;
}

// R5-b: `static_cast<N<V> *>(p)->m` - the class a recorded cast to a pointer or reference names under the binding, made at first
// need as the replay's member access completes it ([temp.inst]/1), cv kept; else null.
const Type *Templates::castObjectClass(syntax::NodeId member, const Substituted &s) {
    const syntax::Tree &st = p_.syntaxTree_;
    const bool arrow = st.text(member).compare(0, 2, "->") == 0;
    if (st.node(member).count != 1) return nullptr;
    syntax::NodeId o = st.child(member, 0);
    while (st.node(o).kind == syntax::Kind::Paren && st.node(o).count == 1) o = st.child(o, 0);
    const std::unordered_map<std::uint32_t, const Type *>::const_iterator r =
        st.node(o).kind == syntax::Kind::Cast && p_.refCastTypes_.count(o.v) == 0 ? p_.castTypes_.find(o.v) : p_.castTypes_.end();
    const Type *c = r != p_.castTypes_.end() && r->second != nullptr ? need(s, r->second).type : nullptr;
    if (c == nullptr || p_.dependentType(c) || !(arrow ? c->isPointer() : c->isReference())) return nullptr;
    c = arrow ? c->pointee() : c->referent();
    return c->unqualified()->isStructOrUnion() && c->unqualified()->isComplete() ? c : nullptr;
}

// R5-o: `(*static_cast<F *>(p))(a...)` or `(*p)(a)`: [over.call.object] on the class the pointer points at under the binding,
// its own operator() - functional:32's model; else null.
const Type *Templates::derefFunctor(syntax::NodeId callee, const Substituted &s) {
    const syntax::Tree &st = p_.syntaxTree_;
    if (!callee.valid()) return nullptr;
    while (st.node(callee).kind == syntax::Kind::Paren && st.node(callee).count == 1) callee = st.child(callee, 0);
    if (st.node(callee).kind != syntax::Kind::Unary || st.text(callee) != "*" || st.node(callee).count != 1) return nullptr;
    syntax::NodeId o = st.child(callee, 0);
    while (st.node(o).kind == syntax::Kind::Paren && st.node(o).count == 1) o = st.child(o, 0);
    const Type *t = nullptr;
    if (st.node(o).kind == syntax::Kind::Cast && p_.refCastTypes_.count(o.v) == 0) {
        const std::unordered_map<std::uint32_t, const Type *>::const_iterator r = p_.castTypes_.find(o.v);
        t = r != p_.castTypes_.end() && r->second != nullptr ? need(s, r->second).type : nullptr;
    } else if (st.node(o).kind == syntax::Kind::Name) {
        const std::unordered_map<std::uint32_t, Parser::Resolved>::const_iterator r = p_.resolutions_.find(o.v);
        if (r != p_.resolutions_.end() && (r->second.what == Parser::Resolved::Local || r->second.what == Parser::Resolved::Member) && r->second.type != nullptr)
            t = substitute(s, r->second.type).type;
        if (t != nullptr && t->isReference()) t = t->referent();
    }
    if (t == nullptr || p_.dependentType(t) || !t->unqualified()->isPointer()) return nullptr;
    const Type *c = t->unqualified()->pointee();
    return c->unqualified()->isStructOrUnion() && c->unqualified()->isComplete() &&
           p_.lookup_.findMemberOwner(c->unqualified(), "operator()") == c->unqualified() ? c : nullptr;
}

// R5 (m8r5e78): `const_cast<C *>(this)->m`, the cast's text read from its keyword, `this` its one operand.
bool Templates::constThisCast(syntax::NodeId member) const {
    const syntax::Tree &st = p_.syntaxTree_;
    if (!member.valid() || st.node(member).kind != syntax::Kind::Member || st.node(member).count != 1 || st.text(member).compare(0, 2, "->") != 0) return false;
    syntax::NodeId o = st.child(member, 0);
    while (st.node(o).kind == syntax::Kind::Paren && st.node(o).count == 1) o = st.child(o, 0);
    return st.node(o).kind == syntax::Kind::Cast && st.node(o).count == 1 && st.text(o).compare(0, 11, "const_cast<") == 0 &&
           st.node(st.child(o, 0)).kind == syntax::Kind::This;
}

// R5 (m8r5k35): `a.second` of `const pair<T1, T2> &a` - a name whose class is an id over the parameters, made at need as
// castObjectClass's, cv kept, when complete; else null. utility:65's operator<.
const Type *Templates::namedObjectClass(syntax::NodeId member, const Substituted &s) {
    const syntax::Tree &st = p_.syntaxTree_;
    const bool arrow = st.text(member).compare(0, 2, "->") == 0;
    if (st.node(member).count != 1) return nullptr;
    syntax::NodeId o = st.child(member, 0);
    while (st.node(o).kind == syntax::Kind::Paren && st.node(o).count == 1) o = st.child(o, 0);
    const std::unordered_map<std::uint32_t, Parser::Resolved>::const_iterator r =
        st.node(o).kind == syntax::Kind::Name ? p_.resolutions_.find(o.v) : p_.resolutions_.end();
    if (r == p_.resolutions_.end() || r->second.type == nullptr || !(overRead(r->second.type) || readLocalMade(s, r->second.type))) return nullptr;
    const Type *c = need(s, r->second.type).type;
    if (c == nullptr || p_.dependentType(c)) return nullptr;
    if (c->isReference()) c = c->referent();
    if (arrow) c = c->isPointer() ? c->pointee() : nullptr;
    return c != nullptr && c->unqualified()->isStructOrUnion() && c->unqualified()->isComplete() ? c : nullptr;
}

// R5: `o.m` of a bound or named class (boundObjectClass, namedObjectClass), m its public data member of a complete class -
// pair's `a.first < b.first` over strings or pairs, an operand its operator binds by reference: m's type at its object's cv; else null.
const Type *Templates::memberOperand(syntax::NodeId id, const Substituted &s) {
    const syntax::Tree &st = p_.syntaxTree_;
    while (st.node(id).kind == syntax::Kind::Paren && st.node(id).count == 1) id = st.child(id, 0);
    if (st.node(id).kind != syntax::Kind::Member || p_.resolutions_.count(id.v) != 0) return nullptr;
    const std::string &t = st.text(id);
    const std::string name = t.substr(t.compare(0, 2, "->") == 0 ? 2 : 1);
    const Type *c = boundObjectClass(id, s);
    if (c == nullptr) c = namedObjectClass(id, s);
    const Member *m = c != nullptr && !name.empty() && name.find_first_of(":~< ") == std::string::npos ? c->unqualified()->findMember(name) : nullptr;
    if (m == nullptr || m->access != Access::Public || m->inVirtualBase != nullptr || m->anonUnion != nullptr || m->ambiguous || m->isVolatile ||
        m->isBitField() || m->type->isReference() || !m->type->unqualified()->isStructOrUnion() || !m->type->unqualified()->isComplete())
        return nullptr;
    return c->isConst() && !m->isMutable ? p_.types_.withConst(m->type) : m->type;
}

// [over.ref]: `it->m` over a local of a bound class, the pointer its own public operator-> answers, as the parser's arrowCalls_.
const Type *Templates::arrowObjectClass(syntax::NodeId member, const Substituted &s) {
    const syntax::Tree &st = p_.syntaxTree_;
    if (arrowsHeld_ == nullptr || st.node(member).count != 1 || st.text(member).compare(0, 2, "->") != 0) return nullptr;
    const syntax::NodeId o = st.child(member, 0);
    const std::unordered_map<std::uint32_t, Parser::Resolved>::const_iterator r =
        st.node(o).kind == syntax::Kind::Name ? p_.resolutions_.find(o.v) : p_.resolutions_.end();
    if (r == p_.resolutions_.end() || r->second.type == nullptr) return nullptr;
    const Type *c = overRead(r->second.type) ? need(s, r->second.type).type : nullptr;
    if (c == nullptr || p_.dependentType(c)) c = autoLocalType(o, s, false);     // `pad->second`, `auto pad = m.find(k)`
    if (c == nullptr) return nullptr;
    if (c->isReference()) c = c->referent();
    return arrowAnswer(c, o);
}

// The class `o->` reaches over a class `c` by its own public operator->, recorded on `o` for the Typer and the lowering; else null.
const Type *Templates::arrowAnswer(const Type *c, syntax::NodeId o) {
    const Type *plain = c->unqualified();
    if (arrowsHeld_ == nullptr || !plain->isStructOrUnion() || !plain->isComplete() || p_.lookup_.findMemberOwner(plain, "operator->") != plain) return nullptr;
    const std::vector<std::size_t> *set = p_.lookup_.overloadsOf(plain->tag() + "::operator->");
    const Signature *f = nullptr;
    for (std::size_t k = 0; set != nullptr && k < set->size(); k++) {
        const Signature &g = p_.lookup_.functions_[(*set)[k]];
        if (!g.params.empty() || g.variadic || (c->isConst() && !g.constThis)) continue;
        if (f == nullptr || (f->constThis && !g.constThis && !c->isConst())) f = &g;
    }
    if (f == nullptr || f->deleted || f->isVirtual || f->isStaticMember || f->access != Access::Public || f->refThis != RefQual::None ||
        !f->returns->isPointer() || !f->returns->pointee()->unqualified()->isStructOrUnion() || !f->returns->pointee()->unqualified()->isComplete())
        return nullptr;
    const std::vector<const Type *> self(1, p_.types_.pointerTo(f->constThis ? p_.types_.withConst(plain) : plain));
    (*arrowsHeld_)[o.v] = std::make_pair(static_cast<std::size_t>(f - &p_.lookup_.functions_[0]), p_.types_.functionType(f->returns, self, false));
    return f->returns->pointee();
}

// The class a `this` node points to under the binding, cv as the member function's, when it is one bound; else null.
const Type *Templates::thisClass(syntax::NodeId o, const Substituted &s) const {
    if (p_.syntaxTree_.node(o).kind != syntax::Kind::This) return nullptr;
    const std::unordered_map<std::uint32_t, Parser::Resolved>::const_iterator r = p_.resolutions_.find(o.v);
    const Type *c = r != p_.resolutions_.end() && r->second.type != nullptr ? substitute(s, r->second.type).type : nullptr;
    c = c != nullptr && c->isPointer() ? c->pointee() : nullptr;
    for (std::size_t q = 0; c != nullptr && q < s.to.size(); q++)
        if (c->unqualified() == boundTo(s.to[q])) return c;
    return nullptr;
}

// `(*this)[i]`: operator[] of the body's own class through `*this` ([over.sub]), ranked as memberCallOn ranks `a.size()`; the
// call's type in `result`. "-" where `e` is no subscript of `*this`; its chosen function is noted where the walk meets it first.
std::string Templates::ownSubscript(syntax::NodeId e, const Substituted &s, std::map<std::uint32_t, std::size_t> *calls,
                                    std::map<std::uint32_t, const Type *> *members, const Type **result) {
    const syntax::Tree &st = p_.syntaxTree_;
    while (st.node(e).kind == syntax::Kind::Paren && st.node(e).count == 1) e = st.child(e, 0);
    if (st.node(e).kind != syntax::Kind::Subscript || st.node(e).count != 2) return "-";
    syntax::NodeId o = st.child(e, 0);
    while (st.node(o).kind == syntax::Kind::Paren && st.node(o).count == 1) o = st.child(o, 0);
    if (st.node(o).kind != syntax::Kind::Unary || st.text(o) != "*" || st.node(o).count != 1) return "-";
    const Type *self = thisClass(st.child(o, 0), s);
    if (self == nullptr) return "-";
    std::size_t chosen = 0;
    const Type *full = nullptr;
    const std::string why = memberCallOn(e, s, *calls, self, "operator[]", &chosen, &full);
    if (!why.empty()) return why + "; its callee operator[] of its own class through *this";
    if (full == nullptr) return "a subscript of its own class through *this, whose operator[] is static";
    (*calls)[e.v] = chosen, (*members)[e.v] = full;
    *result = p_.lookup_.functions_[chosen].returns;
    return std::string();
}

// R5-b's census: `a[i].m`, `(*p).m` or `p[i]->m` refused, by what the name `a` or `p` is under the binding.
const char *Templates::elementShape(syntax::NodeId named, bool arrow, const Substituted &s) const {
    const std::unordered_map<std::uint32_t, Parser::Resolved>::const_iterator r = p_.resolutions_.find(named.v);
    const Type *c = r != p_.resolutions_.end() && r->second.type != nullptr ? substitute(s, r->second.type).type : nullptr;
    if (c != nullptr && c->isReference()) c = c->referent();
    if (c == nullptr) return "an element or *p of a name the read gave no type";
    if (!c->isPointer() && !c->isArray())
        return c->unqualified()->isStructOrUnion() ? "an element or *p of a name of a class, its operator" : "an element or *p of a name of no pointer";
    c = c->pointee();
    if (arrow) c = c->isPointer() ? c->pointee() : nullptr;
    if (c == nullptr || !c->unqualified()->isStructOrUnion()) return "an element or *p of a name, of no class";
    for (std::size_t q = 0; q < s.to.size(); q++)
        if (c->unqualified() == boundTo(s.to[q])->unqualified()) return "an element or *p of a name, of a bound class";
    return "an element or *p of a name, of a class not bound";
}

// R5-m's census: what a mem-initialiser of the bound class `cls` initialises, and from what - counts only.
const char *Templates::memInitShape(syntax::NodeId init, const Type *cls) const {
    const syntax::Tree &st = p_.syntaxTree_;
    const std::string &name = st.text(init);
    const std::string bare = name.substr(0, name.find('<'));
    const std::uint32_t k = st.node(init).count;
    const Member *m = cls != nullptr && cls->isStructOrUnion() ? cls->findMember(name) : nullptr;
    if (m == nullptr) {
        for (std::size_t b = 0; cls != nullptr && b < cls->bases().size(); b++) {
            const Type *bt = cls->bases()[b].type->unqualified();
            if (bt->tag() == name || bt->localName() == name || (bt->isSpecialization() && bt->templateName() == bare)) return "a base by its constructor";
        }
        if (cls != nullptr && (cls->localName() == name || (cls->isSpecialization() && cls->templateName() == bare))) return "the class itself: delegating";
        return "no member or base of the bound class";
    }
    if (m->type->isReference()) return "a reference member";
    if (m->type->isArray()) return "an array member";
    if (m->type->unqualified()->isStructOrUnion()) {
        const syntax::NodeId a = k == 1 ? st.child(init, 0) : syntax::NodeId();
        const std::unordered_map<std::uint32_t, Parser::Resolved>::const_iterator r = a.valid() ? p_.resolutions_.find(a.v) : p_.resolutions_.end();
        if (r != p_.resolutions_.end() && r->second.what == Parser::Resolved::Local) return "a class member from a local or a parameter";
        return k == 0 ? "a class member value-initialised" : "a class member by its constructor";
    }
    return k == 0 ? "a scalar member value-initialised" : k == 1 ? "a scalar member from an expression" : "a scalar member from a list";
}

// R5-i's census: a `new` or `delete` by its form (the read's NewFacts) and the type it makes or frees under the binding.
std::string Templates::newShape(syntax::NodeId id, const Substituted &s) {
    const bool del = p_.syntaxTree_.node(id).kind == syntax::Kind::Delete;
    const std::unordered_map<std::uint32_t, Parser::NewFacts>::const_iterator i = p_.newFacts_.find(id.v);
    if (i == p_.newFacts_.end() || i->second.made == nullptr)
        return del ? "over a held local's member, which the read typed void" : "of a class no pattern had made, which the read recorded none for";
    const Parser::NewFacts &f = i->second;
    std::string out = del ? (f.array ? "delete[] p" : "delete p") : f.nothrow ? "new (std::nothrow) T" : f.userArgs != 0 || f.why.find("placement") != std::string::npos
                    ? "a placement new of the program's allocation function" : f.placed ? "placement new (p) T(args)" : f.array ? "new T[n]" : "new T(args)";
    const Type *m = substitute(s, f.made, del ? Declared : Mapped).type;     // a delete's: an id the read's end cleared, by its key
    if (m == nullptr || p_.dependentType(m)) return out + ", of a type the binding does not carry";
    const Type *u = m->unqualified();
    if (u->isScalar()) return out + ", of a scalar";
    if (!u->isStructOrUnion() || !u->isComplete())     // R5-i's third step: which other type, and whether the read's was dependent
        return out + ", of another type: " + (u->isStructOrUnion() ? (u->templateName().empty() ? "an incomplete class" : "a specialization not completed")
                                              : u->isVoid() ? "void" : u->isArray() ? "an array" : u->isFunction() ? "a function" : "a type that is no class") +
               (p_.dependentType(f.made) ? ", the read's dependent" : ", the read's not dependent");
    if (p_.classAllocator(u, del ? (f.array ? "operatordelete[]" : "operatordelete") : f.array ? "operatornew[]" : "operatornew") != nullptr)
        out += ", of a class with its own allocation function";
    else if (p_.destructorOf(u) != nullptr) out += ", of a class with a destructor";
    else if (!u->tag().empty() && p_.hasConstructors(u->tag())) out += ", of a class with constructors";
    else out += ", of a class with neither";
    return out + (del ? "" : f.init == 0 ? ", no initialiser" : f.init == 1 ? ", value-initialised" : f.init == 2 ? ", one value" : ", a braced list");
}

// R5-i: a `new` or `delete` of a scalar under the binding - the global or placement form the read recorded, no constructor,
// destructor or cookie, its parts as newExpression counts them; a read's `new (a) T` that took the program's allocation function
// over a dependent address is the reserved form where `a` is a pointer under the binding ([expr.new]/14), on `deletes` as placed.
bool Templates::boundNew(syntax::NodeId id, const Substituted &s, std::map<std::uint32_t, Deleted> *deletes) const {
    const std::unordered_map<std::uint32_t, Parser::NewFacts>::const_iterator i = p_.newFacts_.find(id.v);
    if (i == p_.newFacts_.end() || i->second.made == nullptr) return false;
    const Parser::NewFacts &f = i->second;
    const Type *m = substitute(s, f.made).type;
    const syntax::Node n = p_.syntaxTree_.node(id);
    const Type *at = f.userArgs == 1 && n.kind == syntax::Kind::New && n.count != 0 ? addressUnder(p_.syntaxTree_.child(id, 0), s) : nullptr;
    const bool placed = f.placed || (at != nullptr && at->isPointer() && !f.array);
    const Type *u = m != nullptr ? m->unqualified() : nullptr;     // `new __shared_count`: a class the read typed as the binding does, nothing to build
    const bool bare = u != nullptr && f.init == 0 && !placed && !f.array && u == f.made->unqualified() && !p_.dependentType(f.made) && u->isStructOrUnion() &&
                      u->isComplete() && !u->hasDestructor() && !u->hasVptr() && !p_.hasConstructors(u->tag()) && p_.classAllocator(u, "operatornew") == nullptr;
    if (m == nullptr || p_.dependentType(m) || (!u->isScalar() && !bare) || !f.why.empty() || f.symbol.empty() || f.nothrow ||
        (f.userArgs != 0 && !placed) || !f.ctor.empty() || !f.dtor.empty() || f.dslot >= 0 || !f.vectorLoop.empty() || !f.release.empty() || f.init == 3)
        return false;
    const std::uint32_t parts = n.kind == syntax::Kind::Delete ? 1u : (placed ? 1u : 0u) + (f.array ? 1u : 0u) + (f.init >= 2 ? 1u : 0u);
    if (n.count != parts) return false;
    if (f.userArgs != 0) (*deletes)[id.v].made = m, (*deletes)[id.v].placed = true;
    return true;
}

// R5-i step 4: `new (a) T(v)` of a bound class, `a` a pointer under the binding - the reserved form (boundNew's), T built by the
// constructor constructorFor chooses from v as the parser's newExpression resolves it, or v's bytes where the copy is trivial.
bool Templates::boundPlaced(syntax::NodeId id, const Substituted &s, const std::map<std::uint32_t, std::size_t> &calls,
                            std::map<std::uint32_t, Deleted> *deletes) {
    const std::unordered_map<std::uint32_t, Parser::NewFacts>::const_iterator i = p_.newFacts_.find(id.v);
    const syntax::Node n = p_.syntaxTree_.node(id);
    // m8r5e68: `new (p) T()` too (vector:79, :215) - one part, value-initialised ([dcl.init]/8): valuePlaced.
    const bool value = n.count == 1 && i != p_.newFacts_.end() && i->second.init == 1;
    if (i == p_.newFacts_.end() || i->second.made == nullptr || n.kind != syntax::Kind::New || (n.count < 2 && !value)) return false;
    const Parser::NewFacts &f = i->second;
    if ((f.userArgs != 1 && !f.placed) || f.array || f.nothrow || (f.init != 2 && !value) || !f.why.empty() || f.symbol.empty() ||
        !f.ctor.empty() || !f.vectorLoop.empty())
        return false;
    // the read's reserved form (`new (backSlot()) T(v)`) took a pointer, which the binding keeps one
    const Type *at = f.placed ? nullptr : addressUnder(p_.syntaxTree_.child(id, 0), s), *m = substitute(s, f.made).type;
    const Type *u = m != nullptr && !p_.dependentType(m) ? m->unqualified() : nullptr;
    if ((!f.placed && (at == nullptr || !at->isPointer())) || u == nullptr || !u->isStructOrUnion() || u->kind() == Kind::Union || !u->isComplete() ||
        p_.classAllocator(u, "operatornew") != nullptr)
        return false;
    if (value) return valuePlaced(id, u, deletes);
    std::vector<const Type *> argTypes;
    std::vector<std::size_t> moved;
    const std::vector<bool> zeros = zeroLiterals(p_.syntaxTree_, id, 1);
    const Signature *c = nullptr;
    // R5-c step 27: `T(std::move(v))`, a chosen call returning `T &&` - an xvalue of T, built by its move constructor (movedConstructor).
    const std::map<std::uint32_t, std::size_t>::const_iterator x = n.count == 2 ? calls.find(p_.syntaxTree_.child(id, 1).v) : calls.end();
    const Type *xr = x != calls.end() ? p_.lookup_.functions_[x->second].returns : nullptr;
    if (xr != nullptr && xr->isRValueReference() && xr->referent() == u) {     // a const xvalue's copy replays
        const bool trivial = p_.classes_.copyConstructorOf(u) == nullptr && p_.classes_.moveConstructorOf(u) == nullptr;
        if (!trivial && !movedConstructor(u, &c).empty()) return false;
    } else if (!callArgTypes(id, s, &calls, &argTypes, 1, false, &moved).empty()) {
        return false;
    } else if ((c = constCopy(u, argTypes)) == nullptr) {     // a const lvalue of T: its copy constructor, no template's trial (vector's `new (p) T(v)` of a pair)
        // `new (p) thread(f)`: T's constructor template made for the value first, as the replay's newExpression makes it
        const Type *given = argTypes.size() == 1 ? (argTypes[0]->isReference() ? argTypes[0]->referent() : argTypes[0])->unqualified() : nullptr;
        const bool made = returnsConverted_ != nullptr && given != nullptr && given != u && given->isStructOrUnion() &&
                          templateDeduces(Parser::constructorKey(u->tag()), argTypes);
        if (!moved.empty() && !made) return false;     // another class's xvalue: bound by a made template's `F &&` alone
        if (made) instantiateConstructorTemplates(u, argTypes, p_.syntaxTree_.node(id).loc);
        if (!constructorFor(u, argTypes, "a placement new", &c, Ranking::over(&zeros).withTemplatesMade(made).withMoved(&moved)).empty()) return false;
        if (!moved.empty() && (c == nullptr || !c->fromTemplate || c->params.size() != 1 || !c->params[0]->isRValueReference())) return false;
    }
    Deleted d;
    d.made = u, d.placed = true, d.bytes = c == nullptr;
    // Steps 31a/31b: the read's 'G', bound where the constructor may throw - from an xvalue or not (vector:241's `T(*p)`)
    d.guarded = c != nullptr && !c->isNoexcept;
    if (c != nullptr) {
        std::vector<const Type *> full(1, p_.types_.pointerTo(u));
        full.insert(full.end(), c->params.begin(), c->params.end());
        d.ctor = c->symbol, d.ctorSig = p_.types_.functionType(p_.types_.get(Kind::Void), full, false);
    }
    (*deletes)[id.v] = d;
    return true;
}

// m8r5e68, [dcl.init]/8: `new (p) T()` of a bound class - its default constructor (an implicit one's object zeroed first, as
// newExpression's zeroFirst), or, for a class no constructor builds and of scalars alone, the object zeroed (init 1).
bool Templates::valuePlaced(syntax::NodeId id, const Type *u, std::map<std::uint32_t, Deleted> *deletes, bool placed) {
    Deleted d;
    d.made = u, d.placed = placed;
    if (p_.lookup_.overloadsOf(Parser::constructorKey(u->tag())) == nullptr) {
        bool scalars = !u->hasVptr() && u->bases().empty();
        for (const Member &m : u->members()) scalars = scalars && m.type != nullptr && m.type->innermostElement()->isScalar();
        if (!scalars) return false;
    } else {
        const Signature *c = nullptr;
        if (!constructorFor(u, std::vector<const Type *>(), "a placement new", &c, Ranking().withDefaults()).empty() || c == nullptr) return false;
        const std::size_t f = static_cast<std::size_t>(c - &p_.lookup_.functions_[0]);
        if (!c->params.empty() && (c->fromTemplate || u->isSpecialization() || defaultsOf(f, u) == nullptr)) return false;
        if (!c->params.empty()) d.defaulted = f;
        d.zero = c->implicit, d.guarded = !c->isNoexcept;
        std::vector<const Type *> full(1, p_.types_.pointerTo(u));
        full.insert(full.end(), c->params.begin(), c->params.end());
        d.ctor = c->symbol, d.ctorSig = p_.types_.functionType(p_.types_.get(Kind::Void), full, false);
    }
    (*deletes)[id.v] = d;
    return true;
}

// R5: `new T(v)` of a class the read named over its parameters (`new __tree_node<V>(v)`) - the global allocation function the
// read recorded, T made at need (as boundDelete's) and built by the constructor constructorFor chooses from v under the binding.
bool Templates::boundClassNew(syntax::NodeId id, const Substituted &s, const std::map<std::uint32_t, std::size_t> &calls,
                              std::map<std::uint32_t, Deleted> *deletes) {
    const std::unordered_map<std::uint32_t, Parser::NewFacts>::const_iterator i = p_.newFacts_.find(id.v);
    const syntax::Node n = p_.syntaxTree_.node(id);
    if (i == p_.newFacts_.end() || i->second.made == nullptr || n.kind != syntax::Kind::New) return false;
    const Parser::NewFacts &f = i->second;
    const bool value = f.init == 1 && n.count == 0;     // `new T()`, make_owned's empty pack: value-initialised ([dcl.init]/11)
    const bool plain = f.init == 1 && f.made->isStructOrUnion() && f.made->tag().find('<') == std::string::npos &&     // [temp.nondep]: `new Group(k)`
                       !p_.dependentType(f.made);
    if ((n.count == 0 && !value) || f.userArgs != 0 || f.placed || f.array || f.nothrow || (f.init != 2 && !value && !plain) || !f.why.empty() || f.symbol.empty() ||
        f.bytesCopied || (f.ctorZero && !plain) || f.ctorDefaulted || !f.vectorLoop.empty() ||
        (!plain && (f.made->isStructOrUnion() ? f.made->tag().find('<') == std::string::npos : !p_.dependentType(f.made))))
        return false;
    const Substitution m = need(s, f.made);
    const Type *u = m.carried() && !p_.dependentType(m.type) ? m.type->unqualified() : nullptr;
    if (u == nullptr || !u->isStructOrUnion() || u->kind() == Kind::Union || !u->isComplete() || p_.classAllocator(u, "operatornew") != nullptr)
        return false;
    if (value) return valuePlaced(id, u, deletes, false);
    std::vector<const Type *> argTypes;
    const std::vector<bool> zeros = zeroLiterals(p_.syntaxTree_, id, 0);
    const Signature *c = nullptr;
    // `new T(std::move(v))`: an xvalue of a class, ranked as its type, cv kept ([over.ics.rank]/3.2.3: `V &&` over `const V &`)
    const std::map<std::uint32_t, std::size_t>::const_iterator x = n.count == 1 ? calls.find(p_.syntaxTree_.child(id, 0).v) : calls.end();
    const Type *xr = x != calls.end() ? p_.lookup_.functions_[x->second].returns : nullptr;
    const bool xvalue = xr != nullptr && xr->isRValueReference() && xr->referent()->unqualified()->isStructOrUnion();
    if (xvalue) argTypes.push_back(xr->referent());
    std::vector<std::size_t> moved;     // `new T(c, std::forward<P>(p))`: a class's xvalue ranked as its rvalue
    const bool castValue = n.count == 1 && classCastTarget(p_.syntaxTree_.child(id, 0), s) != nullptr;     // `new T(C(v))`: C's prvalue
    const std::string args = xvalue ? std::string() : callArgTypes(id, s, &calls, &argTypes, 0, castValue, &moved);
    const Type *one = args.empty() && argTypes.size() == 1 ? argTypes[0] : nullptr;
    if (one != nullptr && (one->isReference() ? one->referent() : one)->unqualified() == u &&
        p_.classes_.copyConstructorOf(u) == nullptr && p_.classes_.moveConstructorOf(u) == nullptr) {
        Deleted d;     // `new F(f)` of a class whose copy is trivial: f's bytes, as newExpression stores them
        d.made = u, d.bytes = true;
        (*deletes)[id.v] = d;
        return true;
    }
    const bool lvalue = !xvalue && args.empty() && argTypes.size() == 1 && argTypes[0]->isReference() && !argTypes[0]->isRValueReference() &&
                        argTypes[0]->referent()->unqualified()->isStructOrUnion() && argTypes[0]->referent()->unqualified() != u;
    const std::string ctor = xvalue ? xvalueConstructor(u, xr, &c) : lvalue ? xvalueConstructor(u, argTypes[0], &c)
                           : args.empty() ? constructorFor(u, argTypes, "a 'new'", &c, returnsConverted_ != nullptr ? Ranking::over(&zeros).withConverting().withMoved(&moved).withBuiltWinner()
                                                                                                                : Ranking::over(&zeros).withConverting().withMoved(&moved)) : args;
    if (!ctor.empty() || c == nullptr) return false;
    // [over.ics.user]: a value of no class its constructor's class parameter takes, the temporary a converting constructor makes;
    // a by-value one then moved or copied into the parameter, as Parser::classArgument copies it.
    Copies copies;
    for (std::size_t q = 0; returnsConverted_ != nullptr && q < c->params.size() && q < argTypes.size(); q++) {
        const Type *pq = c->params[q];
        if (pq->isReference() && !pq->isRValueReference() && !pq->referent()->isConst()) continue;
        const Type *pc = (pq->isReference() ? pq->referent() : pq)->unqualified();
        const Type *g = (argTypes[q]->isReference() ? argTypes[q]->referent() : argTypes[q])->unqualified();
        if (!pc->isStructOrUnion() || g->isStructOrUnion()) continue;
        const std::vector<std::size_t> *set = p_.lookup_.overloadsOf(Parser::constructorKey(pc->tag()));
        std::size_t conv = 0;
        if (set == nullptr || !rankedBest(*set, std::vector<const Type *>(1, argTypes[q]), "a converted argument", &conv).empty()) return false;
        if (p_.lookup_.functions_[conv].isExplicit || p_.lookup_.functions_[conv].params.size() != 1) return false;
        const std::uint32_t at = p_.syntaxTree_.child(id, static_cast<std::uint32_t>(q)).v;
        (*returnsConverted_)[at] = std::make_pair(conv, temporarySignature(conv));
        if (pq->isReference()) continue;
        const Signature *mv = p_.classes_.moveConstructorOf(pc), *use = mv != nullptr ? mv : p_.classes_.copyConstructorOf(pc);
        if (!pc->nonTrivialCopy() || use == nullptr || use->deleted || use->isExplicit || use->access != Access::Public) return false;
        copies[at] = std::make_pair(static_cast<std::size_t>(use - &p_.lookup_.functions_[0]), pc);
    }
    for (std::size_t q : moved) {
        const Type *pc = q < c->params.size() && !c->params[q]->isReference() ? c->params[q]->unqualified() : nullptr;
        if (pc == nullptr) continue;
        if (q >= p_.syntaxTree_.node(id).count) return false;     // a pack the read kept as one value: no argument of its own
        const Signature *mv = p_.classes_.moveConstructorOf(pc);
        if (mv == nullptr || mv->access != Access::Public || mv->deleted || mv->isExplicit) return false;
        copies[p_.syntaxTree_.child(id, static_cast<std::uint32_t>(q)).v] = std::make_pair(static_cast<std::size_t>(mv - &p_.lookup_.functions_[0]), pc);
    }
    Deleted d;
    d.made = u, d.guarded = !c->isNoexcept;     // newExpression's [expr.new]/20 guard, the read's 'G'
    d.copies = copies;
    std::vector<const Type *> full(1, p_.types_.pointerTo(u));
    full.insert(full.end(), c->params.begin(), c->params.end());
    d.ctor = c->symbol, d.ctorSig = p_.types_.functionType(p_.types_.get(Kind::Void), full, false);
    (*deletes)[id.v] = d;
    return true;
}

// `new T(f(v))`, f returning `V &&`: T's `T(V &&)`, else its `T(const V &)` ([over.ics.rank]/3.2.3); refused where another
// one-parameter constructor, a template or an access could change the choice.
std::string Templates::xvalueConstructor(const Type *u, const Type *xr, const Signature **chosen) {
    const std::string key = Parser::constructorKey(u->tag());
    const std::vector<std::size_t> *set = p_.lookup_.overloadsOf(key);
    const Type *v = xr->referent()->unqualified();
    if (set == nullptr || templateDeduces(key, std::vector<const Type *>(1, xr->referent()))) return "a 'new' from an xvalue: a constructor template";
    const std::function<bool(const Type *)> converts = [&](const Type *k) {     // a conversion function of k or of a base
        for (const Signature &g : p_.lookup_.functions_)
            if (g.owner == k->tag() && Parser::isConversionName(g.name)) return true;
        for (std::size_t b = 0; b < k->bases().size(); b++)
            if (converts(k->bases()[b].type->unqualified())) return true;
        return false;
    };
    if (v == u) {     // [over.ics.rank]/3.2.3: T's own `T(T &&)` over its `T(const T &)`; any other constructor needs a conversion
        const bool rvalue = xr->isRValueReference() && !xr->referent()->isConst();
        const Signature *mv = rvalue ? p_.classes_.moveConstructorOf(u) : nullptr;
        const Signature *cp = mv == nullptr ? p_.classes_.copyConstructorOf(u) : nullptr;
        *chosen = mv != nullptr ? mv : cp != nullptr && cp->params.size() == 1 && cp->params[0]->referent()->isConst() ? cp : nullptr;
        if (*chosen == nullptr || (*chosen)->params.size() != 1 || (*chosen)->access != Access::Public || (*chosen)->deleted) return "a 'new' from an xvalue: no constructor binds it";
        return std::string();
    }
    const Signature *moves = nullptr, *copies = nullptr;
    for (std::size_t k = 0; k < set->size(); k++) {
        const Signature &g = p_.lookup_.functions_[(*set)[k]];
        if (p_.overload_.leastArguments(g) > 1 || g.params.empty()) continue;
        const Type *q = g.params[0];
        const Type *c = (q->isReference() ? q->referent() : q)->unqualified();
        if (c == u) continue;     // T's own copy or move: no conversion of a V reaches it
        if (c->isScalar() && !converts(v)) continue;     // [over.best.ics]: no conversion takes a class to a scalar but its own
        if (c != v || !q->isReference() || g.params.size() != 1) return "a 'new' from an xvalue: a constructor over another type";
        if (q->isRValueReference() && xr->isRValueReference() && !xr->referent()->isConst()) moves = &g;     // no lvalue binds `V &&`
        else if (!q->isRValueReference() && (q->referent()->isConst() || (!xr->isRValueReference() && !xr->referent()->isConst()))) copies = &g;
    }
    *chosen = moves != nullptr ? moves : copies;
    if (*chosen == nullptr || (*chosen)->access != Access::Public || (*chosen)->deleted) return "a 'new' from an xvalue: no constructor binds it";
    return std::string();
}

// The placement `new`s substShape held for their argument's call, asked once requestAll chose it; else the census's reason.
std::string Templates::placedAfter(const Substituted &s, const std::map<std::uint32_t, std::size_t> &calls, std::map<std::uint32_t, Deleted> *deletes) {
    for (std::map<std::uint32_t, Deleted>::iterator d = deletes->begin(); d != deletes->end(); ++d) {
        // `new (p) T(std::move(v))` of a class its constructor builds: the read's 'G' lays the replay's guard on both ABIs (step 31a).
        const syntax::NodeId at(d->first);
        const std::unordered_map<std::uint32_t, Parser::NewFacts>::const_iterator f = p_.newFacts_.find(at.v);
        const bool plain = f != p_.newFacts_.end() && f->second.userArgs == 0 && !f->second.placed;     // `new T(f(v))`, `new T(f(a), b)`: boundClassNew's
        if (d->second.made == nullptr && !(plain ? boundClassNew(at, s, calls, deletes) : boundPlaced(at, s, calls, deletes)))
            return "a 'new' in the body; " + newShape(at, s);
    }
    return std::string();
}

// The casts valueCast held for their operand's call, and the member types' temporaries and class locals substShape held for an
// argument's call (in the walk's order, an inner one first), asked once the walk and requestAll chose it; else the census's reason.
// A dependent-name call refused only for an argument's call the walk has not chosen (NotChosen), held for castsAfter.
bool Templates::heldUnchosen(syntax::NodeId call, const std::string &why) {
    const std::string tail = NotChosen;
    if (castsHeld_ == nullptr || why.size() < tail.size() || why.compare(why.size() - tail.size(), tail.size(), tail) != 0) return false;
    castsHeld_->push_back(call.v);
    return true;
}

// `f().g()`: a member call on a call's result, chosen over the class the binding gives that result, recorded as the call's.
std::string Templates::resultMemberCall(syntax::NodeId call, syntax::NodeId inner, const Substituted &s, std::map<std::uint32_t, std::size_t> *calls,
                                        std::map<std::uint32_t, const Type *> *members) {
    std::size_t chosen = 0;
    const Type *full = nullptr;
    const syntax::NodeId callee = p_.syntaxTree_.child(call, 0);
    bool temporary = false;
    const std::string &t = p_.syntaxTree_.text(callee);
    const Type *obj = resultClass(callee, inner, s, *calls, *members, &temporary);
    if (obj == nullptr && t.compare(0, 2, "->") == 0 && (obj = resultClass(callee, inner, s, *calls, *members, &temporary, false)) != nullptr)
        obj = temporary ? nullptr : arrowAnswer(obj, p_.syntaxTree_.child(callee, 0));     // `a[i]->f()`: the lvalue's own operator->
    const Signature *d = obj != nullptr && temporary ? p_.destructorOf(obj->unqualified()) : nullptr;     // memberTypeTemporary's rule
    const std::string why = obj == nullptr ? std::string("a member call on a call's result the binding gives no complete class")
                          : d != nullptr && (!d->used || d->access != Access::Public || d->deleted) ? std::string("a member call on a call's class temporary whose destructor is not public or not used yet")
                                           : memberCallOn(call, s, *calls, obj, t.substr(t.compare(0, 2, "->") == 0 ? 2 : 1), &chosen, &full);
    if (!why.empty()) return why + "; its callee " + calleeShape(call, s);
    if (full == nullptr && temporary)     // the lowering's staticThrough takes an lvalue or a pointer, never a prvalue
        return std::string("a bound class's static member function called through a call's class temporary; its callee ") + calleeShape(call, s);
    (*calls)[call.v] = (*calls)[callee.v] = chosen;
    if (full != nullptr) (*members)[call.v] = (*members)[callee.v] = full;
    return std::string();
}

std::string Templates::castsAfter(const Substituted &s, std::map<std::uint32_t, std::size_t> *calls,
                                  std::map<std::uint32_t, const Type *> *members, const std::vector<std::uint32_t> &held) {
    for (std::size_t q = 0; q < held.size(); q++) {
        const syntax::NodeId id(held[q]);
        std::size_t chosen = 0;
        std::string why;
        if (p_.syntaxTree_.node(id).kind == syntax::Kind::Var) {     // R5-e: a class local substShape held for its argument's call
            why = ownedLocal(id, s, *calls, &chosen);
            if (!why.empty()) return "a local or a parameter of a class by value, which its constructor builds: " + why;
            if (chosen != static_cast<std::size_t>(-1)) (*calls)[id.v] = chosen;
            continue;
        }
        if (p_.syntaxTree_.node(id).kind != syntax::Kind::Call) continue;
        const syntax::NodeId callee = p_.syntaxTree_.child(id, 0);
        const Type *full = nullptr;
        // R5 (m8r5e12): a dependent-name call over a call the walk had not chosen, asked as the walk would (heldUnchosen).
        const bool member = p_.syntaxTree_.node(callee).kind == syntax::Kind::Name && (p_.syntaxTree_.node(callee).marks & syntax::DependentName) != 0 && foundMembers(callee);
        syntax::NodeId inner = p_.syntaxTree_.node(callee).kind == syntax::Kind::Member && p_.syntaxTree_.node(callee).count == 1 ? p_.syntaxTree_.child(callee, 0) : syntax::NodeId();
        while (inner.valid() && p_.syntaxTree_.node(inner).kind == syntax::Kind::Paren && p_.syntaxTree_.node(inner).count == 1) inner = p_.syntaxTree_.child(inner, 0);
        if (inner.valid() && boundObjectClass(callee, s) == nullptr && p_.syntaxTree_.node(inner).kind == syntax::Kind::Call) {
            why = resultMemberCall(id, inner, s, calls, members);     // the call on a held temporary (memberShape's results)
            if (!why.empty()) return why;
            continue;
        }
        const bool bound = p_.syntaxTree_.node(callee).kind == syntax::Kind::Member && boundObjectClass(callee, s) != nullptr;
        const Type *deref = bound ? nullptr : derefFunctor(callee, s);
        const Type *fixed = !bound && deref == nullptr && p_.syntaxTree_.node(callee).kind == syntax::Kind::Member ? fixedObjectClass(callee) : nullptr;
        const std::string &spelt = p_.syntaxTree_.text(callee);
        if (fixed != nullptr) why = memberCallOn(id, s, *calls, fixed, spelt.substr(spelt.compare(0, 2, "->") == 0 ? 2 : 1), &chosen, &full, true);
        else if (bound) why = boundMemberCall(id, s, *calls, &chosen, &full);
        else if (deref != nullptr) why = memberCallOn(id, s, *calls, deref, "operator()", &chosen, &full);
        else if (!memberTypeTemporary(id, s, *calls, &chosen, &why)) why = member ? dependentMemberCall(id, s, *calls, &chosen, &full) : dependentCall(id, s, *calls, &chosen);
        if (why == DeducedCall) why = "a call a function template answers over a call the walk held, which its requests have passed";
        if (!why.empty()) return why + "; its callee " + calleeShape(id, s);
        if (chosen == static_cast<std::size_t>(-1)) continue;     // a plain class's temporary (plainsHeld_)
        (*calls)[id.v] = chosen;
        if (deref == nullptr) (*calls)[callee.v] = chosen;
        if (full != nullptr) (*members)[id.v] = full;
        if (full != nullptr && deref == nullptr) (*members)[callee.v] = full;
    }
    for (std::size_t q = 0; q < held.size(); q++) {
        const syntax::Kind k = p_.syntaxTree_.node(syntax::NodeId(held[q])).kind;
        if (k == syntax::Kind::Call || k == syntax::Kind::Var) continue;
        std::size_t chosen = 0;
        if (classCastTarget(syntax::NodeId(held[q]), s) != nullptr) {
            const std::string why = classCastTemporary(syntax::NodeId(held[q]), s, *calls, &chosen);
            if (!why.empty()) return why + castShape(syntax::NodeId(held[q]), s);
            if (chosen != static_cast<std::size_t>(-1)) (*calls)[held[q]] = chosen;
            continue;
        }
        const std::string why = valueCast(syntax::NodeId(held[q]), s, calls);
        if (!why.empty()) return why + castShape(syntax::NodeId(held[q]), s);
    }
    return std::string();
}

// A class-typed member passed to a call: bound by an lvalue reference to its own class, at the cv its object allows.
std::string Templates::passedFits(const std::map<std::uint32_t, std::size_t> &calls, const Passed &p) const {
    const std::map<std::uint32_t, std::size_t>::const_iterator k = calls.find(p.call);
    const Signature *f = k != calls.end() && k->second < p_.lookup_.functions_.size() ? &p_.lookup_.functions_[k->second] : nullptr;
    const Type *t = f == nullptr ? nullptr
                  : p.index == Passed::ByThis ? p_.types_.referenceTo(f->constThis ? p_.types_.withConst(p.member->unqualified()) : p.member->unqualified())
                  : p.index < f->params.size() ? f->params[p.index] : nullptr;
    const bool fits = t != nullptr && !p_.dependentType(t) && t->isReference() && !t->isRValueReference() &&
                      t->referent()->unqualified() == p.member->unqualified() && (t->referent()->isConst() || !(p.constObject || p.member->isConst()));
    return fits ? std::string() : "a bound class's member other than a scalar or an array of one, which an operator over it would copy";
}

// `fp(x)` through a pointer to function (pointerCallee), asked once every call is chosen: a reference parameter binds its
// argument as it is - a temporary of another type (`f(std::forward<A>(a))` to a `const std::string &`) is the replay's to make.
std::string Templates::pointerCallsBind(syntax::NodeId body, const Substituted &s, const std::map<std::uint32_t, std::size_t> &calls) {
    std::vector<syntax::NodeId> walk(1, body);
    while (!walk.empty()) {
        const syntax::NodeId n = walk.back();
        walk.pop_back();
        for (std::uint32_t i = 0; i < p_.syntaxTree_.node(n).count; i++) walk.push_back(p_.syntaxTree_.child(n, i));
        const Type *f = p_.syntaxTree_.node(n).kind == syntax::Kind::Call ? pointerCallee(n, s) : nullptr;
        std::vector<const Type *> argTypes;
        if (f == nullptr || !callArgTypes(n, s, &calls, &argTypes).empty() || argTypes.size() != f->params().size()) continue;
        for (std::size_t k = 0; k < argTypes.size(); k++) {
            const Type *given = (argTypes[k]->isReference() ? argTypes[k]->referent() : argTypes[k])->unqualified();
            const Type *to = f->params()[k]->isReference() ? f->params()[k]->referent()->unqualified() : nullptr;
            if (to != nullptr && to != given && !derivesFromClass(given, to))
                return "a call through a pointer to function whose reference parameter binds a temporary of another type";
        }
    }
    return std::string();
}

// Those substShape held for a call its requests chose, asked again over the chosen calls.
std::string Templates::passedAfter(const std::map<std::uint32_t, std::size_t> &calls, const std::vector<Passed> &held) const {
    for (std::size_t q = 0; q < held.size(); q++) {
        const std::string why = passedFits(calls, held[q]);
        if (!why.empty()) return why;
    }
    return std::string();
}

// The type of a placement `new`'s address under the binding: a name the read resolved, `(e)`, or `p + n`, `n + p`, `p - n`.
const Type *Templates::addressUnder(syntax::NodeId id, const Substituted &s) const {
    const syntax::Tree &st = p_.syntaxTree_;
    const syntax::Node n = st.node(id);
    if (n.kind == syntax::Kind::Paren && n.count == 1) return addressUnder(st.child(id, 0), s);
    if (n.kind == syntax::Kind::Binary && n.count == 2 && (st.text(id) == "+" || st.text(id) == "-")) {
        const Type *l = addressUnder(st.child(id, 0), s), *r = addressUnder(st.child(id, 1), s);
        const bool lp = l != nullptr && l->isPointer(), rp = r != nullptr && r->isPointer();
        return lp && !rp && r != nullptr && r->isInteger() ? l : st.text(id) == "+" && rp && l != nullptr && l->isInteger() ? r : nullptr;
    }
    if (n.kind == syntax::Kind::IntLit) return p_.types_.intType();
    const std::unordered_map<std::uint32_t, Parser::Resolved>::const_iterator r = p_.resolutions_.find(id.v);
    if (n.kind != syntax::Kind::Name || r == p_.resolutions_.end() || r->second.type == nullptr) return nullptr;
    const Type *t = substitute(s, r->second.type).type;
    if (t != nullptr && t->isReference()) t = t->referent();
    return t == nullptr || p_.dependentType(t) ? nullptr : t->unqualified();
}

// R5-i: `delete p` of a bound class with no allocation function of its own - deleteExpression's facts under the binding: its
// destructor by symbol, or a virtual one's deleting slot (virtualDestructorCall's type), then the global operator delete. A class
// the read named over its parameters (`delete static_cast<__tree_node<V> *>(n)`, cleared at the read's end) is made at need.
bool Templates::boundDelete(syntax::NodeId id, const Substituted &s, std::map<std::uint32_t, Deleted> *deletes) {
    const std::unordered_map<std::uint32_t, Parser::NewFacts>::const_iterator i = p_.newFacts_.find(id.v);
    if (p_.syntaxTree_.node(id).kind != syntax::Kind::Delete || p_.syntaxTree_.node(id).count != 1 || i == p_.newFacts_.end() ||
        i->second.made == nullptr || !i->second.why.empty() || i->second.array || i->second.symbol.empty())
        return false;     // a read that typed its class already is made from the same facts, its own
    Deleted f;
    const Substitution m = readId(i->second.made->unqualified(), nullptr, nullptr) ? need(s, i->second.made) : substitute(s, i->second.made);
    f.made = m.carried() ? m.type : nullptr;
    const Type *u = f.made != nullptr && !p_.dependentType(f.made) ? f.made->unqualified() : nullptr;
    if (u == nullptr || !u->isStructOrUnion() || !u->isComplete() || u->hasVirtualBase() || p_.classAllocator(u, "operatordelete") != nullptr)
        return false;
    const Signature *dtor = p_.destructorOf(u);
    if (dtor != nullptr && (dtor->deleted || dtor->access != Access::Public)) return false;
    const Type *pt = p_.types_.pointerTo(f.made);
    if (dtor != nullptr && !dtor->isVirtual)
        f.dtor = dtor->symbol, f.dtorSig = p_.types_.functionType(p_.types_.get(Kind::Void), std::vector<const Type *>(1, pt), false);
    if (dtor != nullptr && dtor->isVirtual) {
        const bool ms = p_.target_.microsoftNames();
        const std::vector<VSlot> &slots = p_.classes_.vtables_[u->tag()];
        for (std::size_t k = 0; k < slots.size() && f.dslot < 0; k++)
            if (slots[k].name == (ms ? "~" : "~$deleting")) f.dslot = static_cast<int>(k);
        if (f.dslot < 0) return false;
        std::vector<const Type *> full(1, pt);
        if (ms) full.push_back(p_.types_.get(Kind::UInt));
        f.dtorSig = p_.types_.functionType(ms ? p_.types_.pointerTo(p_.types_.get(Kind::Void)) : p_.types_.get(Kind::Void), full, false);
    }
    (*deletes)[id.v] = f;
    return true;
}

// `delete at.n_`: a member of a local whose class the read left open, which deleteExpression typed void - the member's pointer
// under the binding, freed as boundDelete frees one (no virtual destructor or class operator delete), the read's 'D' its slot.
bool Templates::heldDelete(syntax::NodeId id, const Substituted &s, std::map<std::uint32_t, Deleted> *deletes) {
    const syntax::Tree &st = p_.syntaxTree_;
    const std::unordered_map<std::uint32_t, Parser::NewFacts>::const_iterator i = p_.newFacts_.find(id.v);
    if (st.node(id).kind != syntax::Kind::Delete || st.node(id).count != 1 || (i != p_.newFacts_.end() && i->second.made != nullptr)) return false;
    syntax::NodeId o = st.child(id, 0);
    while (st.node(o).kind == syntax::Kind::Paren && st.node(o).count == 1) o = st.child(o, 0);
    const std::string &t = st.text(o);
    if (st.node(o).kind != syntax::Kind::Member || p_.resolutions_.count(o.v) != 0 || t.size() < 2) return false;
    const std::string name = t.substr(t.compare(0, 2, "->") == 0 ? 2 : 1);
    const Type *c = boundObjectClass(o, s);
    if (c == nullptr) c = thisObjectClass(o, s);
    if (c == nullptr) c = namedObjectClass(o, s);
    if (c == nullptr) c = arrowObjectClass(o, s);
    const Member *m = c != nullptr && name.find_first_of(":~< ") == std::string::npos ? c->unqualified()->findMember(name) : nullptr;
    const Type *pt = m != nullptr && !m->type->isReference() ? m->type->unqualified() : nullptr;
    const Type *u = pt != nullptr && pt->isPointer() ? pt->pointee()->unqualified() : nullptr;
    if (u == nullptr || p_.dependentType(u) || !u->isStructOrUnion() || !u->isComplete() || u->hasVirtualBase() ||
        p_.classAllocator(u, "operatordelete") != nullptr || m->inVirtualBase != nullptr || m->anonUnion != nullptr || m->ambiguous)
        return false;
    const Signature *dtor = p_.destructorOf(u);
    if (dtor != nullptr && (dtor->deleted || dtor->access != Access::Public || dtor->isVirtual)) return false;
    Deleted f;
    f.made = pt->pointee();
    f.symbol = p_.target_.microsoftNames() ? "??3@YAXPEAX@Z" : "_ZdlPv";
    f.operand = o.v;
    if (dtor != nullptr)
        f.dtor = dtor->symbol, f.dtorSig = p_.types_.functionType(p_.types_.get(Kind::Void), std::vector<const Type *>(1, pt), false);
    (*deletes)[id.v] = f;
    return true;
}

// R5-c's census: the callee of a call substShape refuses, by shape - counts only, nothing made.
const char *Templates::calleeShape(syntax::NodeId call, const Substituted &s) const {
    const syntax::Tree &st = p_.syntaxTree_;
    if (st.node(call).count == 0) return "none";
    syntax::NodeId c = st.child(call, 0);
    while (st.node(c).kind == syntax::Kind::Paren && st.node(c).count == 1) c = st.child(c, 0);
    const std::unordered_map<std::uint32_t, Parser::Resolved>::const_iterator r = p_.resolutions_.find(c.v);
    const bool resolved = r != p_.resolutions_.end();
    if (st.node(c).kind == syntax::Kind::Member) {
        if (boundObjectClass(c, s) != nullptr) return "a member of a bound class through . or ->";
        if (thisObjectClass(c, s) != nullptr) return "a member of a bound class through this";
        if (st.node(c).count != 1) return "a member of another object";
        syntax::NodeId o = st.child(c, 0);
        while (st.node(o).kind == syntax::Kind::Paren && st.node(o).count == 1) o = st.child(o, 0);
        const std::unordered_map<std::uint32_t, Parser::Resolved>::const_iterator k = p_.resolutions_.find(o.v);
        if (st.node(o).kind == syntax::Kind::This) return "a member through this, of a class not bound";
        if (k != p_.resolutions_.end() && k->second.what == Parser::Resolved::Member) return "a member of a data member through implicit this";
        if (st.node(o).kind == syntax::Kind::Name) return resolved ? "a member of a name, resolved" : "a member of a name, unresolved";
        return resolved ? "a member of another object, resolved" : "a member of another object, unresolved";
    }
    if (st.node(c).kind != syntax::Kind::Name) return "other";
    const std::string &t = st.text(c);
    if (!resolved) return (st.node(c).marks & syntax::DependentName) != 0 ? "a dependent name" : t.find("::") != std::string::npos ? "a qualified name, unresolved" : "a name, unresolved";
    const std::unordered_map<std::uint32_t, Parser::Resolved>::const_iterator k = p_.resolutions_.find(call.v);
    const Parser::Resolved &w = k != p_.resolutions_.end() ? k->second : r->second;
    const bool held = r->second.what == Parser::Resolved::Member || r->second.what == Parser::Resolved::Local;     // a value, not a function
    // R5-c step 21: a pointer or reference to function is an indirect call; a class under the binding is operator() of an object.
    const Type *ht = held && r->second.type != nullptr ? substitute(s, r->second.type).type : nullptr;
    if (ht != nullptr && ht->isReference()) ht = ht->referent();
    const bool fnPointer = ht != nullptr && (ht->unqualified()->isFunctionPointer() || ht->isFunction());
    if (held && fnPointer) return r->second.what == Parser::Resolved::Member ? "an indirect call through a data member" : "an indirect call through a local";
    if (held && functorCallee(c, s))
        return r->second.what == Parser::Resolved::Member ? "a function object called by name, a data member of a bound class" : "a function object called by name, a local of a bound class";
    if (held) return r->second.what == Parser::Resolved::Member ? "a value called by name, a data member of a type the binding leaves open" : "a value called by name, a local of a type the binding leaves open";
    if (w.hasThis) return w.indirect ? "an implicit member through this, virtual" : "an implicit member through this";
    if (w.owner != nullptr) return "a static member";
    if (t.find("::") == std::string::npos) return "a free function";
    const std::unordered_map<std::uint32_t, Parser::QualifiedFound>::const_iterator q = p_.qualifiedFound_.find(c.v);
    if (q == p_.qualifiedFound_.end()) return "a free function, qualified, its lookup not recorded";
    std::size_t ordinary = 0;
    for (std::size_t k = 0; k < q->second.functions.size(); k++) ordinary += p_.lookup_.functions_[q->second.functions[k]].fromTemplate ? 0 : 1;
    const bool templates = fnTemplates_.count(t.substr(t.rfind("::") + 2)) != 0;
    if (q->second.viaUsing) return "a free function, qualified, across a using-declaration";
    if (templates) return ordinary != 0 ? "a free function, qualified, both ordinary functions and templates" : "a free function, qualified, function templates only";
    return ordinary == 1 ? "a free function, qualified, one ordinary function" : "a free function, qualified, ordinary functions overloaded";
}

// R5-b: `p[i].~T()` of a bound class `d` with a destructor - the parser's destructorCall ([class.dtor]/14): its destructor by
// symbol, the object's address as `this` (Typer::boundCall). Why it replays, or empty with the call kept.
std::string Templates::boundDestructor(syntax::NodeId member, const Type *d, const Substituted &s, std::map<std::uint32_t, std::size_t> *calls,
                                       std::map<std::uint32_t, const Type *> *members) {
    const std::unordered_map<std::uint32_t, const Type *>::const_iterator named = p_.destructorNames_.find(p_.syntaxTree_.node(member).loc);
    if (named == p_.destructorNames_.end()) return "a bound class's destructor called by a qualified name or one the read did not hold";
    if (substitute(s, named->second).type->unqualified() != d) return "a bound class's base's destructor called by name, which destroys that base alone";
    if (!d->isStructOrUnion() || !d->isComplete() || d->hasVirtualBase()) return "a bound class's destructor called by name, of a class with a virtual base";
    const Signature *dtor = p_.destructorOf(d);
    if (dtor == nullptr || dtor->deleted || dtor->access != Access::Public)
        return "a bound class's destructor called by name other than public, whose access the replay checks";
    if (dtor->isVirtual) return "a bound class's virtual destructor called by name, whose `this` the replay keeps in a slot no local names";
    (*calls)[member.v] = static_cast<std::size_t>(dtor - &p_.lookup_.functions_[0]);
    (*members)[member.v] = p_.types_.functionType(p_.types_.voidType(), std::vector<const Type *>(1, p_.types_.pointerTo(d)), false);
    return std::string();
}

static bool derivesFromClass(const Type *cls, const Type *want) {
    for (std::size_t i = 0; cls != nullptr && i < cls->unqualified()->bases().size(); i++)
        if (cls->unqualified()->bases()[i].type->unqualified() == want || derivesFromClass(cls->unqualified()->bases()[i].type, want)) return true;
    return false;
}

// R5-b's census: a non-public member of a bound class named through an object, by where the made body stands - counts only.
const char *Templates::accessShape(const Member &m, const Type *c, const Type *madeClass) const {
    const Type *owner = (m.declaredIn != nullptr ? m.declaredIn : c)->unqualified();
    const Type *made = madeClass != nullptr ? madeClass->unqualified() : nullptr;
    if (made == owner) return m.access == Access::Private ? "private, from the bound class's own member" : "protected, from the bound class's own member";
    if (made != nullptr && m.access == Access::Protected && derivesFromClass(made, owner)) return "protected, from a member of a bound class derived from it";
    for (const Type *e = made != nullptr ? made->enclosing() : nullptr; e != nullptr; e = e->enclosing())
        if (e->unqualified() == owner) return "from a member of a class nested in it";
    if (p_.friends_.count(owner->tag()) != 0 || p_.friendClasses_.count(owner->tag()) != 0)
        return made != nullptr ? "from a member of another class, the owner naming friends" : "from a function template, the owner naming friends";
    return made != nullptr ? "from a member of another class, no friend" : "from a function template, no friend";
}

// R5-b's census: the shape of the object of a member substShape refuses as reached by no name - counts only, nothing made.
const char *Templates::memberObjectShape(syntax::NodeId member, const Substituted &s) const {
    typedef syntax::Kind Kind;
    const syntax::Tree &st = p_.syntaxTree_;
    const bool arrow = st.text(member).compare(0, 2, "->") == 0;
    if (st.node(member).count != 1) return "other";
    syntax::NodeId o = st.child(member, 0);
    while (st.node(o).kind == Kind::Paren && st.node(o).count == 1) o = st.child(o, 0);
    const Kind k = st.node(o).kind;
    if (k == Kind::This) return arrow ? "this->" : "other";
    if (k == Kind::Unary && st.text(o) == "*" && st.node(o).count == 1 && st.node(st.child(o, 0)).kind == Kind::This) return "(*this).";
    if (k == Kind::Call) return "a call's result";
    if (k == Kind::Member) return "a member";
    if ((k == Kind::Subscript || k == Kind::Unary) && p_.resolutions_.count(o.v) != 0) return "an overloaded operator's result";
    if ((k == Kind::Subscript || k == Kind::Unary) && st.node(o).count >= 1) {
        const Kind x = st.node(st.child(o, 0)).kind;
        if (x == Kind::Name) return elementShape(st.child(o, 0), arrow, s);
        return x == Kind::Member ? "an element or *p of a member" : x == Kind::Name ? "an element or *p of a name" : x == Kind::This ? "*this" : "an element or *p of another";
    }
    if (k != Kind::Name) return syntax::kindName(k);
    const std::unordered_map<std::uint32_t, Parser::Resolved>::const_iterator r = p_.resolutions_.find(o.v);
    const Type *c = r != p_.resolutions_.end() && r->second.type != nullptr ? substitute(s, r->second.type).type : nullptr;
    if (c != nullptr && c->isReference()) c = c->referent();
    if (c != nullptr && arrow) c = c->isPointer() ? c->pointee() : nullptr;
    if (c == nullptr || !c->unqualified()->isStructOrUnion()) return "a local or parameter of no class";
    const std::string &t = st.text(member);
    const std::string name = t.substr(arrow ? 2 : 1);
    if (name.empty() || name.find_first_of(":~< ") != std::string::npos || c->unqualified()->findMember(name) == nullptr)
        return "a local or parameter of a class, no data member of that name";
    for (std::size_t q = 0; q < s.to.size(); q++)
        if (c->unqualified() == boundTo(s.to[q])->unqualified()) return "a local or parameter of a bound class";
    return "a local or parameter of a class not bound";
}

// R5-d's census: the node (its kind, operator and the class operand's place) and the operand's form - counts only.
std::string Templates::operatorShape(syntax::NodeId op, syntax::NodeId operand, const Substituted &s) {
    typedef syntax::Kind Kind;
    const syntax::Tree &st = p_.syntaxTree_;
    const Kind k = st.node(op).kind;
    const std::string returned = k == Kind::Return ? boundReturn(operand, s, true) : std::string();
    std::string out = k == Kind::Return ? "a return " + (returned.empty() ? std::string("by reference to its class") : returned)
                                        : std::string(syntax::kindName(k)) + " `" + st.text(op) + "`";
    if (st.node(op).count == 2) out += st.child(op, 0).v == operand.v ? " left" : " right";
    syntax::NodeId o = operand;
    while (st.node(o).kind == Kind::Paren && st.node(o).count == 1) o = st.child(o, 0);
    const bool deref = (st.node(o).kind == Kind::Unary && st.text(o) == "*" && st.node(o).count == 1) || (st.node(o).kind == Kind::Subscript && st.node(o).count == 2);
    const syntax::NodeId named = deref ? st.child(o, 0) : o;
    const std::unordered_map<std::uint32_t, Parser::Resolved>::const_iterator r = p_.resolutions_.find(named.v);
    if (st.node(named).kind != Kind::Name || r == p_.resolutions_.end() || r->second.type == nullptr)
        return out + ", its operand an element or *p of " + (st.node(named).kind == Kind::Name ? "a name unresolved" : syntax::kindName(st.node(named).kind));
    const Type *t = substitute(s, r->second.type).type;
    const bool ref = t->isReference();
    if (ref) t = t->referent();
    if (deref) t = t->isPointer() ? t->pointee() : t;
    bool bound = false;
    for (std::size_t q = 0; q < s.to.size(); q++) bound = bound || t->unqualified() == boundTo(s.to[q])->unqualified();
    return out + ", its operand " + (deref ? (st.node(o).kind == Kind::Subscript ? "p[i]" : "*p") : ref ? "a reference" : "a name") +
           (bound ? " of a bound class" : " of a class not bound");
}

// R5-f: `return e;`, e boundObject's: by a reference to e's own class (its cv kept or added) nothing is copied - the address is
// returned, as the read's; by value a class copied by bytes is the lowering's, one with a copy of its own buildReturned's form 4.
std::string Templates::boundReturn(syntax::NodeId operand, const Substituted &s, bool classBound, syntax::NodeId ret) {
    typedef syntax::Kind Kind;
    const syntax::Tree &st = p_.syntaxTree_;
    bool unnamed = false;
    syntax::NodeId at = operand;
    while (st.node(at).kind == Kind::Paren && st.node(at).count == 1) at = st.child(at, 0);
    const bool self = st.node(at).kind == Kind::Unary && st.text(at) == "*" && st.node(at).count == 1;
    const Type *obj = self && thisClass(st.child(at, 0), s) != nullptr ? thisClass(st.child(at, 0), s) : boundObjectType(operand, s, classBound, &unnamed);
    const Type *rt = bodyReturns_;
    if (rt == nullptr || p_.dependentType(rt)) return "with a return type the binding does not carry";
    if (!rt->isReference()) {
        syntax::NodeId o = operand;
        while (st.node(o).kind == Kind::Paren && st.node(o).count == 1) o = st.child(o, 0);
        const bool deref = (st.node(o).kind == Kind::Unary && st.node(o).count == 1) || st.node(o).kind == Kind::Subscript;
        const std::unordered_map<std::uint32_t, Parser::Resolved>::const_iterator r = p_.resolutions_.find((deref ? st.child(o, 0) : o).v);
        const Parser::Resolved::What w = r != p_.resolutions_.end() ? r->second.what : Parser::Resolved::None;
        const std::string copied = returnCopy(obj, w, r != p_.resolutions_.end() ? r->second.serial : -1,
                                              r != p_.resolutions_.end() ? r->second.type : nullptr, deref, ret);
        if (copied != "-") return copied;
        if (deref) return w == Parser::Resolved::This ? "by value, *this copied" : "by value, *p or p[i] copied";
        return w == Parser::Resolved::Local ? "by value, a local or parameter by name (NRVO when a local)"
             : w == Parser::Resolved::Member ? "by value, a member copied" : "by value, other";
    }
    if (rt->isRValueReference()) return "by an rvalue reference";
    if (obj == nullptr || rt->referent()->unqualified() != obj->unqualified()) return "by reference to another class, a base or what the read does not name";
    if (obj->isConst() && !rt->referent()->isConst()) return "by reference dropping its const";
    return std::string();
}

// R5-f (m8r5f4): `return e;` by value, e a parameter, `*this`, `*p` or `p[i]` of the returned class: its bytes, or buildReturned's
// form 4 - the move constructor for a parameter by value, else the copy - on returnsHeld_; a local the replay may build in place (NRVO) is refused. "-": not this.
std::string Templates::returnCopy(const Type *obj, int what, int serial, const Type *declared, bool deref, syntax::NodeId ret) {
    const Type *cls = bodyReturns_ != nullptr ? bodyReturns_->unqualified() : nullptr;
    if (obj == nullptr || cls == nullptr || !cls->isStructOrUnion()) return "-";
    if (obj->unqualified() != cls) return "by value, from another class, a base or what the read does not name";
    if (!cls->isComplete() || cls->polymorphic() || cls->hasVirtualBase()) return "by value, of a class incomplete, polymorphic or with a virtual base";
    bool param = deref;     // `*p`, `p[i]`, `*this`: an lvalue copied, never the named return value
    std::string name;
    for (std::size_t k = 0; !deref && returnFrames_ != nullptr && k < returnFrames_->size(); k++)
        if ((*returnFrames_)[k].kind == 'd' && (*returnFrames_)[k].serial == serial) param = (*returnFrames_)[k].param, name = (*returnFrames_)[k].name;
    // R5 (m8r5k25): the function door's local `Str<C> r(a); return r;` the replay's nrvoNamed does not choose - copied as a parameter is.
    const bool copiedLocal = bodyOpen_ != static_cast<std::size_t>(-1) && what == Parser::Resolved::Local && !param && !name.empty() &&
                             p_.nrvoNamed(bodyOpen_) != name;
    if (!copiedLocal && readReturns_ != nullptr && readReturns_->unqualified()->isStructOrUnion() && overRead(readReturns_))
        return "by value, a class the read named over its parameters, whose read lays locals the replay does not";
    // m8r5f5: the member door's own class (the read class, which the binding maps) copied from `*this` or a reference: its read
    // lays a local the replay does not (Box<int>::self, from - frame differ); a parameter by value is the replay's frame.
    if (readReturns_ != nullptr && readReturns_->unqualified()->isStructOrUnion() && readReturns_->unqualified() != cls &&
        (deref || declared == nullptr || declared->isReference()))
        return "by value, the read's own class copied from `*this` or a reference, whose read lays a local the replay does not";
    const bool member = what == Parser::Resolved::Member && !deref && declared != nullptr && !declared->isReference() && !cls->nonTrivialCopy() &&
                        !cls->hasDestructor();     // `return d_;`: its bytes
    if (what != Parser::Resolved::Local && what != Parser::Resolved::This && !member) return "by value, of what is no local, parameter or `this`";
    const bool readBuilt = readReturns_ != nullptr && readReturns_->unqualified() == cls;     // the read chose as the replay chooses
    if (!param && !copiedLocal && readBuilt && cls->nonTrivialCopy()) return std::string();
    if (!param && !copiedLocal && cls->nonTrivialCopy())     // nrvoCandidate's: a class copied by bytes is never built in place
        return "by value, a local by name, which the replay may build in the caller's object (NRVO)";
    if (!cls->nonTrivialCopy()) return cls->hasDestructor() ? "by value, a class with a destructor copied by its bytes" : std::string();
    const bool xvalue = !deref && declared != nullptr && !declared->isReference() && !obj->isConst();     // [class.copy]/32
    const Signature *mv = p_.classes_.moveConstructorOf(cls), *use = xvalue && mv != nullptr ? mv : p_.classes_.copyConstructorOf(cls);
    if (use == nullptr || use->deleted || use->isExplicit || use->fromTemplate || use->access != Access::Public || use->params.size() != 1 ||
        !use->params[0]->isReference())
        return "by value, by a copy or move constructor absent, deleted, explicit, a template's or not public";
    std::vector<const Type *> ps(1, p_.types_.pointerTo(cls));
    ps.push_back(use->params[0]);
    if (returnsHeld_ != nullptr && ret.valid()) (*returnsHeld_)[ret.v] = std::make_pair(use->symbol, p_.types_.functionType(p_.types_.get(Kind::Void), ps, false));
    return std::string();
}

// The function door's `T f(...)`, T bound to a class: every `return e;` one returnCopy takes, else the replay's.
std::string Templates::returnsCopied(syntax::NodeId body, const Substituted &s, std::vector<std::uint32_t> *operators) {
    const syntax::Tree &st = p_.syntaxTree_;
    const bool classBound = classBoundIn(s.to);
    for (std::vector<syntax::NodeId> work(1, body); !work.empty(); ) {
        const syntax::NodeId id = work.back();
        work.pop_back();
        for (std::uint32_t c = 0; c < st.node(id).count; c++) work.push_back(st.child(id, c));
        if (st.node(id).kind != syntax::Kind::Return) continue;
        syntax::NodeId e = st.node(id).count == 1 ? st.child(id, 0) : syntax::NodeId();
        while (e.valid() && st.node(e).kind == syntax::Kind::Paren && st.node(e).count == 1) e = st.child(e, 0);
        const Type *made = e.valid() ? classCastTarget(e, s) : nullptr;     // `return To(r);`: a prvalue of the returned class, copied as bytes
        if (made != nullptr && bodyReturns_ != nullptr && made == bodyReturns_->unqualified() && !made->hasDestructor()) { returnedCasts_.insert(e.v); continue; }
        if (e.valid() && st.node(e).kind == syntax::Kind::Binary && bodyReturns_ != nullptr && !bodyReturns_->hasDestructor() && !bodyReturns_->nonTrivialCopy()) {
            operators->push_back(e.v);     // `return a.f() - b.f();`: the chosen operator's class by bytes, asked once chosen
            continue;
        }
        if (st.node(id).count != 1 || !boundObject(st.child(id, 0), s, classBound)) return "a bound class returned by value, which its copy would build";
    }
    return std::string();
}

// The census's form and target of a cast (R5-h): `(T)e` is read at its `(`, `T(e)` and `T{e}` at T, the named four by name.
std::string Templates::castShape(syntax::NodeId id, const Substituted &s) const {
    const syntax::Tree &st = p_.syntaxTree_;
    const std::string &t = st.text(id);
    const char *const named[] = { "static_cast<", "const_cast<", "reinterpret_cast<", "dynamic_cast<" };
    std::string form;
    for (const char *k : named)
        if (t.compare(0, std::string(k).size(), k) == 0) form = std::string(k, std::string(k).size() - 1);
    const std::size_t at = st.node(id).loc;
    if (form.empty()) form = at < p_.src_.text().size() && p_.src_.text()[at] == '(' ? "C-style" : "functional";
    const std::unordered_map<std::uint32_t, const Type *>::const_iterator c = p_.castTypes_.find(id.v);
    const Type *to = c != p_.castTypes_.end() && c->second != nullptr ? substitute(s, c->second).type : nullptr;
    std::string target = p_.refCastTypes_.count(id.v) != 0 || (to == nullptr && t.find('&') != std::string::npos) ? "a reference"
                       : to == nullptr ? (form == "dynamic_cast" ? "a pointer" : "no type recorded")
                       : p_.dependentType(to) ? "a dependent type" : to->isVoid() ? "void" : to->isStructOrUnion() ? "a class"
                       : to->isPointer() ? "a pointer" : to->isMemberPointer() ? "a member pointer" : "a scalar";
    return "; " + form + " to " + target + (st.node(id).count == 1 ? "" : st.node(id).count == 0 ? ", no operand" : ", operands");
}

// [over.match.call]/3: `o.f(x)` or `p->f(x)` over a bound class, ranked over the class's members of that name as the replay's
// memberCallWith ranks them; `full` the record's function type, `this` first - a base's function on the base, as it converts.
std::string Templates::boundMemberCall(syntax::NodeId call, const Substituted &s, const std::map<std::uint32_t, std::size_t> &calls,
                                       std::size_t *chosen, const Type **full) {
    const syntax::NodeId callee = p_.syntaxTree_.child(call, 0);
    const std::string &t = p_.syntaxTree_.text(callee);
    return memberCallOn(call, s, calls, boundObjectClass(callee, s), t.substr(t.compare(0, 2, "->") == 0 ? 2 : 1), chosen, full);
}

// R5 (m8r5e16), [expr.call]/1: `o.fp(x)` over a bound class whose data member fp points to a function, or (R5-o) `fp(x)` for a
// data member or a local fp, or `(*static_cast<F *>(p))(x)`, a pointer to function under the binding, called through it (the
// Typer's call through a pointer); non-variadic, no class returned, its parameters scalars, references or classes copied as bytes.
const Type *Templates::pointerCallee(syntax::NodeId call, const Substituted &s) const {
    const syntax::Tree &st = p_.syntaxTree_;
    syntax::NodeId callee = st.node(call).count != 0 ? st.child(call, 0) : syntax::NodeId();
    while (callee.valid() && st.node(callee).kind == syntax::Kind::Paren && st.node(callee).count == 1) callee = st.child(callee, 0);
    if (!callee.valid()) return nullptr;
    const auto held = [&](syntax::NodeId n) -> const Type * {
        const std::unordered_map<std::uint32_t, Parser::Resolved>::const_iterator r = p_.resolutions_.find(n.v);
        if (r == p_.resolutions_.end() || (r->second.what != Parser::Resolved::Local && r->second.what != Parser::Resolved::Member) ||
            r->second.type == nullptr || !p_.dependentType(r->second.type))
            return nullptr;
        const Type *t = substitute(s, r->second.type).type;
        return t != nullptr && t->isReference() ? t->referent() : t;
    };
    const Type *f = nullptr;
    if (st.node(callee).kind == syntax::Kind::Member) {
        const Type *c = boundObjectClass(callee, s);
        const std::string &t = st.text(callee);
        const Member *m = c != nullptr ? c->unqualified()->findMember(t.substr(t.compare(0, 2, "->") == 0 ? 2 : 1)) : nullptr;
        f = m != nullptr && m->type->unqualified()->isPointer() ? m->type->unqualified()->pointee() : nullptr;
    } else if (st.node(callee).kind == syntax::Kind::Name) {
        const Type *t = held(callee);
        f = t == nullptr ? nullptr : t->unqualified()->isPointer() ? t->unqualified()->pointee() : t;
    } else if (st.node(callee).kind == syntax::Kind::Unary && st.text(callee) == "*" && st.node(callee).count == 1) {
        syntax::NodeId o = st.child(callee, 0);
        while (st.node(o).kind == syntax::Kind::Paren && st.node(o).count == 1) o = st.child(o, 0);
        const Type *t = nullptr;
        if (st.node(o).kind == syntax::Kind::Cast && p_.refCastTypes_.count(o.v) == 0) {
            const std::unordered_map<std::uint32_t, const Type *>::const_iterator r = p_.castTypes_.find(o.v);
            t = r != p_.castTypes_.end() && r->second != nullptr && p_.dependentType(r->second) ? substitute(s, r->second).type : nullptr;
        } else if (st.node(o).kind == syntax::Kind::Name) {
            t = held(o);
        }
        t = t != nullptr && t->unqualified()->isPointer() ? t->unqualified()->pointee() : nullptr;
        f = t == nullptr ? nullptr : t->unqualified()->isPointer() ? t->unqualified()->pointee() : t;
    }
    if (f == nullptr || !f->isFunction() || f->isVariadicFn() || p_.dependentType(f) || f->params().size() + 1 != st.node(call).count)
        return nullptr;
    for (std::size_t q = 0; q < f->params().size(); q++) {
        const Type *by = f->params()[q];     // a class by value is one copied as bytes: the read recorded no copy for another
        if (!by->isScalar() && !by->isReference() &&
            (!by->isStructOrUnion() || p_.destructorOf(by) != nullptr || by->nonTrivialCopy() || by->polymorphic() || by->hasVirtualBase()))
            return nullptr;
    }
    return f->returns()->isVoid() || f->returns()->isScalar() || f->returns()->isStructOrUnion() ? f : nullptr;
}

// R5-c step 21, [over.call.object]/1: `m(x)` for a data member or a local m whose type under the binding is a class - its own
// operator(), ranked as boundMemberCall ranks, on that object (the lowering's functorMember for a member).
std::string Templates::functorCall(syntax::NodeId call, const Substituted &s, const std::map<std::uint32_t, std::size_t> &calls,
                                   std::size_t *chosen, const Type **full) {
    const syntax::NodeId callee = p_.syntaxTree_.child(call, 0);
    const Parser::Resolved &r = p_.resolutions_.at(callee.v);
    const Type *obj = r.type != nullptr ? substitute(s, r.type).type : nullptr;
    if (obj != nullptr && obj->isReference()) obj = obj->referent();
    if (obj == nullptr || p_.dependentType(obj) || !obj->unqualified()->isStructOrUnion() || p_.lookup_.findMemberOwner(obj->unqualified(), "operator()") != obj->unqualified())
        return "a function object called by name whose class the binding does not make, or whose operator() a base declares";
    return memberCallOn(call, s, calls, obj, "operator()", chosen, full, true);
}

bool Templates::functorCallee(syntax::NodeId callee, const Substituted &s) const {
    if (!callee.valid() || p_.syntaxTree_.node(callee).kind != syntax::Kind::Name) return false;
    const std::unordered_map<std::uint32_t, Parser::Resolved>::const_iterator r = p_.resolutions_.find(callee.v);
    if (r == p_.resolutions_.end() || (r->second.what != Parser::Resolved::Member && r->second.what != Parser::Resolved::Local) || r->second.type == nullptr)
        return false;
    const Type *t = substitute(s, r->second.type).type;
    if (t != nullptr && t->isReference()) t = t->referent();
    return t != nullptr && !p_.dependentType(t) && t->unqualified()->isStructOrUnion();
}

// `f().m` or `f()->m`: f()'s result as the body chose the call (its member call's, a temporary's class, the function's or the
// read's under the binding) - a prvalue of a class or a reference's referent (`->`: a pointer's pointee), cv kept; else null.
const Type *Templates::resultClass(syntax::NodeId member, syntax::NodeId inner, const Substituted &s, const std::map<std::uint32_t, std::size_t> &calls,
                                   const std::map<std::uint32_t, const Type *> &members, bool *temporary, bool through) const {
    const std::map<std::uint32_t, const Type *>::const_iterator m = members.find(inner.v);
    const std::map<std::uint32_t, std::size_t>::const_iterator c = calls.find(inner.v);
    const std::unordered_map<std::uint32_t, Parser::Resolved>::const_iterator r = p_.resolutions_.find(inner.v);
    const Type *f = r != p_.resolutions_.end() && r->second.type != nullptr ? substitute(s, r->second.type).type : nullptr;
    const Type *t = m != members.end() && m->second != nullptr && m->second->isFunction() ? m->second->returns()
                  : c != calls.end() ? (boundTemporary(c->second) != nullptr ? boundTemporary(c->second) : p_.lookup_.functions_[c->second].returns)
                  : f == nullptr ? nullptr : r->second.what == Parser::Resolved::Call && f->isFunction() ? f->returns()
                  : r->second.what == Parser::Resolved::Temporary ? f : nullptr;
    if (t == nullptr || p_.dependentType(t)) return nullptr;
    *temporary = !t->isReference() && !t->isPointer();
    if (t->isReference()) t = t->referent();
    if (through && p_.syntaxTree_.text(member).compare(0, 2, "->") == 0) t = t->isPointer() ? t->pointee() : nullptr;
    return t != nullptr && t->unqualified()->isStructOrUnion() && t->unqualified()->isComplete() && t->unqualified()->kind() != Kind::Union ? t : nullptr;
}

// `for (x : o.m)`, `o` a name of a bound class: the member's class, cv of the object's and the member's ([expr.ref]/4); else null.
const Type *Templates::boundMemberRange(syntax::NodeId range, const Substituted &s) const {
    const syntax::Tree &st = p_.syntaxTree_;
    if (st.node(range).kind != syntax::Kind::Member || st.text(range).compare(0, 1, ".") != 0) return nullptr;
    const Type *k = boundObjectClass(range, s);
    const std::string name = st.text(range).substr(1);
    const Member *m = k != nullptr && name.find_first_of(":~< ") == std::string::npos ? k->unqualified()->findMember(name) : nullptr;
    if (m == nullptr || m->type == nullptr || m->type->isReference() || m->isBitField() || m->isVolatile ||
        !m->type->unqualified()->isStructOrUnion() || !m->type->unqualified()->isComplete()) return nullptr;
    return k->isConst() && !m->isMutable ? p_.types_.withConst(m->type) : m->type;
}

// R5: a read's range-for over the dependent object named by `range` (Parser::dependentRangeFor): under `s` a class whose own
// begin and end, chosen as `range.begin()` would be, return one pointer - std::vector's iterators - else why not.
std::string Templates::rangeEnds(syntax::NodeId range, const Substituted &s, RangeMade *out) {
    const std::unordered_map<std::uint32_t, Parser::Resolved>::const_iterator r = p_.resolutions_.find(range.v);
    const Type *c = boundMemberRange(range, s);
    if (c == nullptr && (p_.syntaxTree_.node(range).kind != syntax::Kind::Name || r == p_.resolutions_.end() || r->second.type == nullptr))
        return "a range-based 'for' over a dependent range other than a name or a bound class's member";
    if (c == nullptr) c = need(s, r->second.type).type;
    if (c != nullptr && c->isReference()) c = c->referent();
    if (c == nullptr || p_.dependentType(c) || !c->unqualified()->isStructOrUnion() || !c->unqualified()->isComplete())
        return "a range-based 'for' over a dependent range the binding makes no complete class";
    if (p_.lookup_.findMemberOwner(c->unqualified(), "begin") == nullptr || p_.lookup_.findMemberOwner(c->unqualified(), "end") == nullptr)
        return "a range-based 'for' over a bound class with no member begin and end, whose ends argument-dependent lookup finds";
    const std::map<std::uint32_t, std::size_t> none;
    for (int e = 0; e < 2; e++) {
        const std::string why = memberCallOn(range, s, none, c, e != 0 ? "end" : "begin", e != 0 ? &out->end : &out->begin, e != 0 ? &out->endType : &out->beginType);
        if (!why.empty()) return why + "; a range-based 'for''s " + (e != 0 ? "end" : "begin");
    }
    if (out->beginType == nullptr || out->endType == nullptr) return "a range-based 'for' over a bound class whose begin or end is static";
    out->iter = out->beginType->returns()->unqualified();
    if (!out->iter->isPointer() || out->endType->returns()->unqualified() != out->iter || !out->iter->pointee()->isComplete())
        return "a range-based 'for' over a bound class whose begin and end return other than one pointer to a complete type";
    return std::string();
}

// R5: each range-for of the read over a dependent range, its ends under `s` (rangeEnds), where its variable is a reference to the
// element or a scalar from a scalar one, as the lowering's rangeForStmt takes them.
std::string Templates::rangesMade(syntax::NodeId body, const Substituted &s, Bound *made) {
    const syntax::Tree &st = p_.syntaxTree_;
    for (std::vector<syntax::NodeId> work(1, body); !work.empty(); ) {
        const syntax::NodeId id = work.back();
        work.pop_back();
        for (std::uint32_t c = 0; c < st.node(id).count; c++) work.push_back(st.child(id, c));
        const std::unordered_map<std::uint32_t, int>::const_iterator parts = p_.forParts_.find(id.v);
        if (st.node(id).kind != syntax::Kind::For || st.node(id).count != 3 || p_.rangeCalls_.count(id.v) != 0 ||
            (parts != p_.forParts_.end() && (parts->second & 8) != 0) || st.node(st.child(id, 1)).kind != syntax::Kind::Var) continue;
        const syntax::NodeId range = st.child(id, 0);
        const std::unordered_map<std::uint32_t, Parser::Resolved>::const_iterator r = p_.resolutions_.find(range.v);
        const Type *under = r != p_.resolutions_.end() && r->second.type != nullptr ? substitute(s, r->second.type).type : nullptr;
        if (under != nullptr && (under->isReference() ? under->referent() : under)->isArray()) continue;
        RangeMade m;
        const std::string why = rangeEnds(range, s, &m);
        if (!why.empty()) return why;
        const std::unordered_map<std::uint32_t, const Type *>::const_iterator v = p_.declaredTypes_.find(st.child(id, 1).v);
        const Type *vt = v != p_.declaredTypes_.end() ? substitute(s, v->second).type : nullptr;
        const Type *elem = m.iter->pointee();
        const bool bound = vt != nullptr && vt->isReference() && vt->referent()->unqualified() == elem->unqualified() &&
                           (vt->referent()->isConst() || !elem->isConst());
        if (!bound && (vt == nullptr || !vt->isScalar() || !elem->isScalar()))
            return "a range-based 'for' over a dependent range whose variable is no reference to its element nor a scalar from a scalar";
        made->ranges[id.v] = m;
    }
    return std::string();
}

// [temp.deduct.call]/4: `v.assign(n, T())` beside `template <class It> assign(It, It)` - one parameter deduced from two
// arguments of different types fails, so no member template of the name is a candidate.
bool Templates::templatesUndeduced(syntax::NodeId call, const Substituted &s, const std::map<std::uint32_t, std::size_t> &calls,
                                   const Type *owner, const std::string &name) {
    const std::map<std::string, std::vector<TemplateDecl> >::const_iterator t = memberTemplates_.find(owner->unqualified()->tag() + "::" + name);
    std::vector<const Type *> argTypes;
    if (t == memberTemplates_.end() || !callArgTypes(call, s, &calls, &argTypes, 1, true).empty()) return false;
    for (const Type *&a : argTypes) {
        if (a->isReference()) a = a->referent();
        a = (a->isArray() || a->isFunction() ? p_.decayedType(a) : a)->unqualified();
    }
    for (const TemplateDecl &d : t->second) {
        const Type *f = d.pattern;
        if (f == nullptr || !f->isFunction() || f->isVariadicFn() || f->params().size() != argTypes.size()) return false;
        bool fails = false;
        for (std::size_t i = 0; i < argTypes.size(); i++)
            for (std::size_t j = i + 1; f->params()[i]->kind() == Kind::TemplateParam && j < argTypes.size(); j++)
                fails = fails || (f->params()[j] == f->params()[i] && argTypes[j] != argTypes[i]);
        if (!fails) return false;
    }
    return true;
}

std::string Templates::memberCallOn(syntax::NodeId call, const Substituted &s, const std::map<std::uint32_t, std::size_t> &calls,
                                    const Type *obj, const std::string &name, std::size_t *chosen, const Type **full, bool copies) {
    const Type *plain = obj->unqualified();
    const Type *templated = name.empty() ? nullptr : p_.memberTemplateOwner(plain, name);
    if (name.empty() || name.find_first_of(":~<> ") != std::string::npos || (templated != nullptr && !templatesUndeduced(call, s, calls, templated, name)))
        return "a member call on a bound class by a qualified, operator, destructor or template name, which the replay looks up";
    const Type *owner = p_.lookup_.findMemberOwner(plain, name);
    const std::vector<std::size_t> *set = owner != nullptr ? p_.lookup_.overloadsOf(owner->tag() + "::" + name) : nullptr;
    if (set == nullptr || set->empty()) return "a member call on a bound class that names no member function of it";
    if (owner != plain) {
        int paths = 0;
        bool moved = false;     // `this` converted to a base at a nonzero offset: the replay lays a `.bp` slot for it, the read none
        for (std::size_t q = 0; q < plain->bases().size(); q++) {
            const Type::BaseSpec &b = plain->bases()[q];
            if (b.type->unqualified() == owner) paths += b.direct && !b.isVirtual && b.access == Access::Public && !plain->hasVirtualBase() ? 1 : 2;
            moved = moved || (b.type->unqualified() == owner && b.offset != 0);
        }
        if (paths != 1) return "a member call on a bound class of a function its base declares other than as one public, non-virtual direct base";
        if (moved) return "a member call on a bound class of a function a base at a nonzero offset declares, whose conversion the replay lays a slot for";
    }
    std::vector<const Type *> argTypes, given;
    std::vector<std::size_t> moved;
    const std::string why = callArgTypes(call, s, &calls, &argTypes, 1, true, &moved);
    if (!why.empty()) return "a member call on a bound class over an argument the read does not type here (" + why + ")";
    bool refs = false;     // R5-c step 28: a class lvalue (callArgTypes refuses a prvalue) or a reference parameter - rankedBest's, bindsAsItIs
    for (std::size_t q = 0; q < argTypes.size(); q++) {
        given.push_back((argTypes[q]->isReference() ? argTypes[q]->referent() : argTypes[q])->unqualified());
        refs = refs || !given.back()->isScalar();
    }
    bool copied = copiesRead(call);     // the read's 'I' lays each copy by value after the result, where no argument's own slot was read
    for (std::uint32_t q = 1; copied && q < p_.syntaxTree_.node(call).count; q++) copied = !argumentSlotRead(p_.syntaxTree_.child(call, q));
    std::vector<std::size_t> viable, cands;
    std::vector<std::vector<Rank> > ranks;
    for (std::size_t k = 0; k < set->size(); k++) {
        const Signature &f = p_.lookup_.functions_[(*set)[k]];
        // R5-c: a complete class returned is the call's temporary, as implicitMemberCall's (R5-f); `end() const` beside `end()`.
        // R5-b: an lvalue reference returned is its referent's lvalue ([expr.call]/11), as callArgTypes takes it.
        const Type *rt = f.returns->isReference() && !f.returns->isRValueReference() ? f.returns->referent()->unqualified() : f.returns->unqualified();
        bool scalars = !f.variadic && !f.deleted && f.owner == owner->tag() && p_.overload_.leastArguments(f) == f.params.size() &&
                       f.refThis == RefQual::None && (rt->isVoid() || rt->isScalar() || (rt->isStructOrUnion() && rt->isComplete() && rt->kind() != Kind::Union));
        for (std::size_t q = 0; scalars && q < f.params.size(); q++) {
            const Type *to = f.params[q]->isReference() ? f.params[q]->referent()->unqualified() : nullptr;     // `C &&`: m8r5e39's
            scalars = f.params[q]->isScalar() || to != nullptr ||     // a scalar's `T &&` ranked by rankedBest, bound as it is or refused,
                      (f.params[q]->isStructOrUnion() && ((!f.params[q]->nonTrivialCopy() && p_.destructorOf(f.params[q]) == nullptr) ||
                                                          (q < argTypes.size() && !argTypes[q]->isReference() && f.params[q]->nonTrivialCopy())));     // or a class copied as bytes, or built by its constructor
            refs = refs || !f.params[q]->isScalar();
            if (f.params[q]->isStructOrUnion() && q < argTypes.size() && !argTypes[q]->isReference() &&
                std::find(moved.begin(), moved.end(), q) == moved.end() && !f.params[q]->nonTrivialCopy() && !copied)
                return "a member call on a bound class over a class's prvalue copied by value, whose temporary the replay lays first";
        }
        if (!scalars)
            return "a member call on a bound class beside a candidate over a class, an rvalue reference, a default, variadic arguments or another object qualifier";
        if (f.params.size() != given.size() || (obj->isConst() && !f.constThis && !f.isStaticMember)) continue;     // a static one has no object
        // [over.ics.rank]/3.2.6: a non-const object binds the non-const twin's object parameter better than the const one's.
        bool twin = false;
        for (std::size_t j = 0; f.constThis && !obj->isConst() && j < set->size(); j++)
            twin = twin || (!p_.lookup_.functions_[(*set)[j]].constThis && p_.lookup_.functions_[(*set)[j]].params == f.params);
        if (!twin) cands.push_back((*set)[k]);
    }
    for (std::size_t k = 0; !refs && k < cands.size(); k++) {
        const Signature &f = p_.lookup_.functions_[cands[k]];
        std::vector<Rank> rank;
        for (std::size_t q = 0; q < given.size() && (rank.empty() || rank.back() != Rank::None); q++) {
            RankedArgument a;
            a.type = given[q]->id();
            a.lvalue = argTypes[q]->isReference();
            rank.push_back(p_.overload_.rankArgument(a, f.params[q]));
        }
        if (rank.empty() || rank.back() != Rank::None) viable.push_back(cands[k]), ranks.push_back(rank);
    }
    std::size_t picked = 0;
    const std::string ranked = refs ? rankedBest(cands, argTypes, "a member call on a bound class", &picked, Ranking::over(nullptr).withOwnLoser()) : std::string();
    if (!ranked.empty()) return ranked;
    if (refs) viable.assign(1, picked);     // [over.ics.ref]: an lvalue of the class bound as it is - identity, no temporary
    const int best = refs ? 0 : viable.empty() ? -1 : p_.overload_.bestViable(viable, ranks, given, false);
    if (best < 0) return "a member call on a bound class with no best candidate, which the replay refuses";
    const Signature &f = p_.lookup_.functions_[viable[static_cast<std::size_t>(best)]];
    if (refs && !bindsAsItIs(f, argTypes, true, copies, nullptr, true)) return "a member call on a bound class over a reference that binds no lvalue of its type as it is";
    for (std::size_t q = 0; q < f.params.size() && q < argTypes.size(); q++) {     // `g.add(P(e))`: P's move or copy constructor the replay calls
        const Type *pc = f.params[q]->isStructOrUnion() && !argTypes[q]->isReference() && std::find(moved.begin(), moved.end(), q) == moved.end()
                         ? f.params[q]->unqualified() : nullptr;
        if (pc == nullptr || !pc->nonTrivialCopy()) continue;
        const Signature *mv = p_.classes_.moveConstructorOf(pc), *use = mv != nullptr ? mv : p_.classes_.copyConstructorOf(pc);
        const Signature *d = p_.destructorOf(pc);
        if (use == nullptr || use->deleted || use->fromTemplate || use->access != Access::Public || (d != nullptr && (d->deleted || d->access != Access::Public)))
            return "a member call on a bound class over a class's prvalue by value whose move or copy constructor or destructor is not public";
        if (!use->used) p_.noteUsed(static_cast<std::size_t>(use - &p_.lookup_.functions_[0]));
        if (d != nullptr && !d->used) p_.noteUsed(static_cast<std::size_t>(d - &p_.lookup_.functions_[0]));
        // `t_.erase(DIt(at))`: a cast's temporary, which the replay copies by that constructor - the read of a dependent call noted none
        const syntax::NodeId arg = p_.syntaxTree_.child(call, static_cast<std::uint32_t>(q) + 1);
        if (copiesHeld_ != nullptr && p_.temporaryBuilt_.count(arg.v) != 0)
            (*copiesHeld_)[arg.v] = std::make_pair(static_cast<std::size_t>(use - &p_.lookup_.functions_[0]), pc);
    }
    for (std::size_t q = 0; q < moved.size(); q++)
        if (!f.params[moved[q]]->isRValueReference() && !f.params[moved[q]]->isStructOrUnion())     // a class by value: copied as an lvalue is
            return "a member call on a bound class over a class's xvalue its parameter does not bind as `T &&`";
    const std::vector<std::size_t> &others = refs ? cands : viable;
    for (std::size_t k = 0; f.constThis && !obj->isConst() && k < others.size(); k++)
        if (!p_.lookup_.functions_[others[k]].constThis) return "a member call on a bound class whose const and non-const candidates differ in parameters";
    Member asked = Member();     // R5 (m8r5k1): S8b's question of the made class, as a data member's
    asked.name = name, asked.access = f.access, asked.declaredIn = owner != plain ? owner : nullptr;
    if (!p_.accessibleIn(madeIn(s.from, s.to), std::string(), plain, asked)) return "a bound class's member function other than public, whose access the replay checks";
    if (f.isStaticMember) {     // [expr.ref]/4.3.1: the object evaluated, f called with no `this` (the lowering's staticThrough): no full type
        *full = nullptr, *chosen = viable[static_cast<std::size_t>(best)];
        return std::string();
    }
    if (f.isVirtual) return "a bound class's virtual member function, which the replay calls through its slot";
    if (obj->isConst() && !f.constThis) return "a bound class's non-const member function on a const object, which the replay refuses";
    std::vector<const Type *> params(1, p_.types_.pointerTo(f.constThis ? p_.types_.withConst(owner) : owner));
    params.insert(params.end(), f.params.begin(), f.params.end());
    *full = p_.types_.functionType(f.returns, params, f.variadic);
    *chosen = viable[static_cast<std::size_t>(best)];
    return std::string();
}

// R5-c: `f(x)` or `this->f(x)` in a member body ([class.mfct.non-static]/2), resolved by the read on the read class (`f(t)` may be
// type-dependent): the bound class's own function of that name whose signature is the read's under the binding, as memberCallWith calls it.
std::string Templates::implicitMemberCall(syntax::NodeId call, const Substituted &s, const std::map<std::uint32_t, std::size_t> &calls,
                                          std::size_t *chosen, const Type **full, syntax::NodeId use) {
    const syntax::Tree &st = p_.syntaxTree_;
    const Parser::Resolved &r = p_.resolutions_.at(call.v);
    const std::string &t = st.text(st.child(call, 0));
    const std::string name = st.node(st.child(call, 0)).kind == syntax::Kind::Member ? t.substr(t.compare(0, 2, "->") == 0 ? 2 : 1) : t;
    if (r.indirect || r.vslot >= 0) return "a virtual member function called through `this`, which the replay calls through its slot";
    if (r.type == nullptr || !r.type->isFunction() || r.type->params().empty() || name.find_first_of(":<~ ") != std::string::npos)
        return "a member call through `this` by a qualified, operator or template name, or one the read recorded no function type for";
    const Type *ft = substitute(s, r.type).type;
    const Type *self = ft != nullptr && ft->isFunction() && ft->params()[0]->isPointer() ? ft->params()[0]->pointee() : nullptr;
    const Type *made = self != nullptr ? self->unqualified() : nullptr;
    bool own = false;
    for (std::size_t q = 0; made != nullptr && q < s.to.size(); q++) own = own || made == boundTo(s.to[q]);
    const Type *const into = madeIn(s.from, s.to);
    // A base's function on one public non-virtual direct base at offset zero: `this` is its address, as the lowering's toBase gives it.
    int base = 0;     // 1: that path; 2: any other path to it
    for (std::size_t q = 0; !own && made != nullptr && into != nullptr && into->isStructOrUnion() && q < into->bases().size(); q++) {
        const Type::BaseSpec &b = into->bases()[q];
        if (b.type->unqualified() == made)
            base += b.direct && !b.isVirtual && b.access == Access::Public && !into->hasVirtualBase() && b.offset == 0 ? 1 : 2;
    }
    own = own || base == 1;
    if (!own && base != 0) return "a member call through `this` of a base's function at a nonzero offset or by another path";
    if (!own || p_.dependentType(ft)) return "a member call through `this` of a function the binding does not carry";
    if (ft->isVariadicFn()) return "a member call through `this` of a function with variadic arguments";
    if (st.node(call).count != ft->params().size()) return "a member call through `this` of a function with a default argument";
    // R5-f: a class returned is the call's temporary, the lowering's as any call's (classResult; destroyedResult at the full end).
    const Type *rt = ft->returns();
    // An lvalue reference returned is its referent's lvalue ([expr.call]/11): a scalar's, or a class's returned as the body's own
    // reference, destroyed by name or discarded; any other use of a class's lvalue replays.
    const syntax::Kind uk = use.valid() ? st.node(use).kind : syntax::Kind::Null;
    const bool kept = rt->isReference() && !rt->isRValueReference() &&
                      (rt->referent()->isScalar() || uk == syntax::Kind::ExprStmt || (uk == syntax::Kind::Return && bodyReturns_ == rt) ||
                       (uk == syntax::Kind::Member && st.text(use).compare(0, 2, ".~") == 0));
    if (rt->isReference() && !kept) return "a member call through `this` of a function returning a reference";
    if (!kept && !(rt->isVoid() || rt->isScalar()) && (!rt->isStructOrUnion() || !rt->isComplete() || rt->unqualified()->kind() == Kind::Union))
        return "a member call through `this` of a function returning a class the binding does not complete, or a union";
    bool refs = (st.node(call).marks & (syntax::TypeDependent | syntax::DependentName)) != 0;     // ranked: the read's choice may not stand
    for (std::uint32_t c = 1; c < st.node(call).count; c++) refs = refs || (st.node(st.child(call, c)).marks & syntax::TypeDependent) != 0;
    for (std::size_t q = 1; q < ft->params().size(); q++) {
        if (!ft->params()[q]->isScalar() && !ft->params()[q]->isReference()) return "a member call through `this` of a function over a class argument";
        refs = refs || !ft->params()[q]->isScalar();
    }
    const std::vector<std::size_t> *set = p_.lookup_.overloadsOf(made->unqualified()->tag() + "::" + name);
    const std::vector<const Type *> params(ft->params().begin() + 1, ft->params().end());
    for (std::size_t k = 0; set != nullptr && k < set->size(); k++) {
        const Signature &f = p_.lookup_.functions_[(*set)[k]];
        if (f.params != params || f.constThis != self->isConst() || f.isStaticMember || f.isVirtual || f.deleted || f.returns != ft->returns()) continue;
        // A reference parameter or a type-dependent argument: the set ranked over the bound argument types as requestCall ranks it,
        // the read's choice its best, each reference binding its lvalue as it is (bindsAsItIs) - a class's by `&` alone.
        std::vector<const Type *> argTypes;
        std::size_t best = (*set)[k];
        const std::string why = refs ? callArgTypes(call, s, &calls, &argTypes) : std::string();
        if (!why.empty()) return "a member call through `this` over a reference or type-dependent argument: " + why;
        const std::string ranked = refs ? rankedBest(*set, argTypes, "a member call through `this` over a reference or type-dependent argument", &best)
                                        : std::string();
        if (!ranked.empty()) return ranked;
        if (refs && (best != (*set)[k] || !bindsAsItIs(f, argTypes)))
            return "a member call through `this` over a reference that binds no lvalue of its type as it is, or ranked apart from the read";
        *chosen = (*set)[k], *full = ft;
        return std::string();
    }
    return "a member call through `this` whose function the bound class does not declare with the read's signature";
}

// The read class's members went with the read's layer (popLayer), so their symbols are in no table: the parser's mark says so.
bool Templates::foundMembers(syntax::NodeId callee) const {
    return (p_.syntaxTree_.node(callee).marks & syntax::FoundMember) != 0;
}

// A call passed a scoped call (`G::get(x)`), which substShape asks only once its walk ends (scopedCall).
bool Templates::overScopedCall(syntax::NodeId call) const {
    const syntax::Tree &st = p_.syntaxTree_;
    for (std::uint32_t c = 1; c < st.node(call).count; c++) {
        const syntax::NodeId a = st.child(call, c);
        if (st.node(a).kind == syntax::Kind::Call && st.node(a).count != 0 && p_.scopedCallees_.count(st.child(a, 0).v) != 0) return true;
    }
    return false;
}

// R5-c step 12: `f(t)` by a dependent name whose definition's lookup found members: no ADL ([basic.lookup.argdep]/3); the bound
// class's set (or a zero-offset base's) ranked over the bound argument types, the body's `this` the implied object.
std::string Templates::dependentMemberCall(syntax::NodeId call, const Substituted &s, const std::map<std::uint32_t, std::size_t> &calls,
                                           std::size_t *chosen, const Type **full) {
    const syntax::Tree &st = p_.syntaxTree_;
    const std::string name = st.text(st.child(call, 0));
    const Type *into = madeIn(s.from, s.to);
    if (into == nullptr || !into->isStructOrUnion() || bodyThis_ < 0 || name.find_first_of(":<~ ") != std::string::npos)
        return "a dependent-name call of a member outside a bound class's member function, or by an operator or template name";
    const Type *owner = p_.lookup_.findMemberOwner(into, name);
    bool base = owner == into;
    for (std::size_t q = 0; !base && owner != nullptr && q < into->bases().size(); q++) {
        const Type::BaseSpec &b = into->bases()[q];
        base = b.type->unqualified() == owner->unqualified() && b.direct && !b.isVirtual && b.access == Access::Public && !into->hasVirtualBase() && b.offset == 0;
    }
    const std::vector<std::size_t> *set = owner != nullptr ? p_.lookup_.overloadsOf(owner->unqualified()->tag() + "::" + name) : nullptr;
    if (!base || set == nullptr) return "a dependent-name call of a member of a base at a nonzero offset or by another path, or of none";
    // The implied object: a const body's `this` reaches the const members alone; a non-const one prefers a non-const twin.
    std::vector<std::size_t> viable;
    bool allConst = true;     // a non-const body's `this` binds each the same way ([over.match.funcs]/4), so the arguments alone rank them
    for (std::size_t k = 0; k < set->size(); k++) allConst = allConst && p_.lookup_.functions_[(*set)[k]].constThis;
    for (std::size_t k = 0; k < set->size(); k++) {
        const Signature &f = p_.lookup_.functions_[(*set)[k]];
        const std::size_t given = st.node(call).count - 1;
        if (f.isStaticMember || f.variadic || (given >= p_.overload_.leastArguments(f) && given < f.params.size()))
            return "a dependent-name call of a member beside a static or variadic one, or one its defaults make viable";
        bool twin = false;
        for (std::size_t j = 0; f.constThis && bodyThis_ == 0 && j < set->size(); j++)
            twin = twin || (!p_.lookup_.functions_[(*set)[j]].constThis && p_.lookup_.functions_[(*set)[j]].params == f.params);
        if (f.constThis && bodyThis_ == 0 && !twin && !allConst) return "a dependent-name call of a member beside a const one with no non-const twin";
        if (f.constThis == (bodyThis_ == 1) || allConst) viable.push_back((*set)[k]);
    }
    std::vector<const Type *> argTypes;
    const std::string why = callArgTypes(call, s, &calls, &argTypes, 1, true);
    if (!why.empty()) return "a dependent-name call of a member: " + why;
    std::size_t best = 0;
    const std::string ranked = rankedBest(viable, argTypes, "a dependent-name call of a member", &best, Ranking::over(nullptr).withOwnLoser());
    if (!ranked.empty()) return ranked;
    const Signature &f = p_.lookup_.functions_[best];
    ownLosers_.erase(st.child(call, 0).v);
    if (ownLoserClass_ != nullptr && f.returns->isStructOrUnion())
        return "a dependent-name call of a member returning a class beside an own-class loser, both slots laid in an order the read does not know";
    bool temporary = false;     // the loser's slot follows an argument that makes a class temporary (string:305), none else (:204)
    for (std::vector<syntax::NodeId> work(st.node(call).count > 1 ? 1 : 0, call); ownLoserClass_ != nullptr && !work.empty() && !temporary; ) {
        const syntax::NodeId id = work.back();
        work.pop_back();
        const std::map<std::uint32_t, std::size_t>::const_iterator m = id.v != call.v ? calls.find(id.v) : calls.end();
        temporary = st.node(id).kind == syntax::Kind::Call && m != calls.end() && boundTemporary(m->second) != nullptr;
        for (std::uint32_t k = id.v != call.v ? 0 : 1; k < st.node(id).count; k++) work.push_back(st.child(id, k));
    }
    if (temporary) ownLosers_[st.child(call, 0).v] = ownLoserClass_;
    if (f.isVirtual || f.deleted || (owner != into && f.access == Access::Private)) return "a dependent-name call of a virtual, deleted or base-private member";
    // R5: a class returned is the call's temporary (R5-f's rule), its slot laid where the read logged the call (layFrame's 'T');
    // an lvalue reference returned is its referent's lvalue ([expr.call]/11) and lays nothing, as memberCallWith's (R5-b).
    const bool lref = f.returns->isReference() && !f.returns->isRValueReference();
    const Type *rt = lref ? f.returns->referent()->unqualified() : f.returns->unqualified();
    if (f.returns->isRValueReference()) return "a dependent-name call of a member returning an rvalue reference";
    if (!(rt->isVoid() || rt->isScalar()) && (!rt->isStructOrUnion() || !rt->isComplete() || rt->kind() == Kind::Union))
        return "a dependent-name call of a member returning a union or a class the binding does not complete";
    if (!lref && rt->isStructOrUnion() && p_.destructorOf(rt) != nullptr) return "a dependent-name call of a member returning a class with a destructor";
    for (std::size_t q = 0; q < f.params.size(); q++)
        if (!f.params[q]->isScalar() && !f.params[q]->isReference() &&
            (f.params[q]->unqualified() != (argTypes[q]->isReference() ? argTypes[q]->referent() : argTypes[q])->unqualified() ||
             (argTypes[q]->isReference() && (f.params[q]->nonTrivialCopy() || p_.destructorOf(f.params[q]) != nullptr))))
            return "a dependent-name call of a member over a class argument other than a prvalue of its own class";
    if (!bindsAsItIs(f, argTypes, true, true)) return "a dependent-name call of a member over a reference that binds no lvalue of its type as it is";
    std::vector<const Type *> params(1, p_.types_.pointerTo(f.constThis ? p_.types_.withConst(owner) : owner));
    params.insert(params.end(), f.params.begin(), f.params.end());
    *full = p_.types_.functionType(f.returns, params, f.variadic);
    *chosen = best;
    return std::string();
}

// R5-g: a `?:` arm's type under `s`, `*lvalue` set for an lvalue: the read's record of a name, member or call, the bound class's
// member, a made call's function, or a built-in operator's rule over such operands; null where none answers.
const Type *Templates::armUnder(syntax::NodeId arm, const Substituted &s, const std::map<std::uint32_t, std::size_t> &calls,
                                const std::map<std::uint32_t, const Type *> &members, bool *lvalue) {
    typedef syntax::Kind SK;
    const syntax::Tree &st = p_.syntaxTree_;
    const syntax::Node n = st.node(arm);
    const std::string &op = st.text(arm);
    const std::unordered_map<std::uint32_t, Parser::Resolved>::const_iterator r = p_.resolutions_.find(arm.v);
    const Type *read = r != p_.resolutions_.end() ? r->second.type : nullptr;
    *lvalue = false;
    bool la = false, lb = false;
    const Type *a = n.count > 0 && n.kind != SK::Call ? armUnder(st.child(arm, 0), s, calls, members, &la) : nullptr;
    const Type *b = n.count > 1 && n.kind != SK::Call ? armUnder(st.child(arm, 1), s, calls, members, &lb) : nullptr;
    if (r != p_.resolutions_.end() && r->second.what == Parser::Resolved::Call && n.kind != SK::Call) return nullptr;     // a class's operator
    if (n.kind == SK::Conditional) {     // a nested `?:` (string's compare): scalar arms of one type, or arithmetic by the usual conversions
        bool lc = false;
        const Type *c = n.count == 3 ? armUnder(st.child(arm, 2), s, calls, members, &lc) : nullptr;
        if (b == nullptr || c == nullptr || !(b->isArithmetic() || b->isEnumeration() || b->isPointer()) ||
            !(c->isArithmetic() || c->isEnumeration() || c->isPointer())) return nullptr;
        if (b->unqualified() == c->unqualified()) return lb && lc && b == c ? (*lvalue = true, b) : b->unqualified();
        return b->isArithmetic() && c->isArithmetic() ? p_.usualArithmetic(b, c) : nullptr;
    }
    if (a != nullptr && a->isArray()) a = p_.types_.pointerTo(a->pointee());
    if (b != nullptr && b->isArray()) b = p_.types_.pointerTo(b->pointee());
    switch (n.kind) {
    case SK::Paren: *lvalue = la; return n.count == 1 ? a : nullptr;
    case SK::New: {     // `p ? new C : 0`: the pointer the new makes, the new itself asked where the walk meets it
        const std::unordered_map<std::uint32_t, Parser::NewFacts>::const_iterator f = p_.newFacts_.find(arm.v);
        const Type *t = f != p_.newFacts_.end() && f->second.made != nullptr ? substitute(s, f->second.made).type : nullptr;
        return t != nullptr && !p_.dependentType(t) ? p_.types_.pointerTo(t) : nullptr;
    }
    case SK::IntLit: case SK::CharLit: case SK::FloatLit: return p_.literalType(arm);     // the parser's, by its token
    case SK::WordLit: return op == "true" || op == "false" ? p_.types_.get(Kind::Bool) : nullptr;
    case SK::Name: case SK::Member: case SK::This: {
        if (read == nullptr && n.kind == SK::Member) {
            const Type *c = boundObjectClass(arm, s);
            if (c == nullptr) c = thisObjectClass(arm, s);
            const Member *m = c != nullptr ? c->unqualified()->findMember(op.substr(op.compare(0, 2, "->") == 0 ? 2 : 1)) : nullptr;
            if (m == nullptr || m->type->isReference()) return nullptr;
            *lvalue = true;
            return c->isConst() ? p_.types_.withConst(m->type) : m->type;
        }
        typedef Parser::Resolved R;
        if (read == nullptr || !(r->second.what == R::Local || r->second.what == R::Global || r->second.what == R::Member ||
                                 r->second.what == R::StaticMember || r->second.what == R::Enumerator || r->second.what == R::This)) return nullptr;
        const Type *t = need(s, read).type;
        *lvalue = r->second.what != R::Enumerator && r->second.what != R::This;
        return t != nullptr && t->isReference() ? (*lvalue = true, t->referent()) : t;
    }
    case SK::Call: {
        if (r != p_.resolutions_.end() && r->second.what == Parser::Resolved::Temporary)     // `C()` of a class the read knew: that class
            return n.count == 1 && read != nullptr && !p_.dependentType(read) && read->unqualified()->isStructOrUnion() ? read->unqualified() : nullptr;
        const std::map<std::uint32_t, const Type *>::const_iterator m = members.find(arm.v);
        const std::map<std::uint32_t, std::size_t>::const_iterator k = calls.find(arm.v);
        const Type *f = m != members.end() ? m->second : r != p_.resolutions_.end() && r->second.what == Parser::Resolved::Call ? need(s, read).type : nullptr;
        const Type *t = m == members.end() && k != calls.end() ? p_.lookup_.functions_[k->second].returns : f != nullptr && f->isFunction() ? f->returns() : nullptr;
        if (pointerCallee(arm, s) != nullptr) t = pointerCallee(arm, s)->returns();     // the read's record is no record
        return t != nullptr && t->isReference() ? (*lvalue = true, t->referent()) : t;
    }
    case SK::Unary:
        if (a == nullptr || n.count != 1) return nullptr;
        if (op == "*") return a->isPointer() && !a->pointee()->isFunction() ? (*lvalue = true, a->pointee()) : nullptr;
        if (op == "&") return la ? p_.types_.pointerTo(a) : nullptr;
        if (op == "!") return a->isScalar() ? p_.rules().truthType() : nullptr;
        if (op == "++" || op == "--") return la && (a->isArithmetic() || a->isPointer()) ? (*lvalue = true, a) : nullptr;
        return (op == "-" || op == "+" || op == "~") && a->isArithmetic() ? p_.promote(a) : nullptr;
    case SK::Postfix: return a != nullptr && la && (a->isArithmetic() || a->isPointer()) ? a->unqualified() : nullptr;
    case SK::Subscript:
        if (a != nullptr && b != nullptr && a->isPointer() && b->isInteger()) return *lvalue = true, a->pointee();
        return a != nullptr && b != nullptr && b->isPointer() && a->isInteger() ? (*lvalue = true, b->pointee()) : nullptr;
    case SK::Binary:
        if (a == nullptr || b == nullptr || !a->isScalar() || !b->isScalar()) return nullptr;
        if (op == "==" || op == "!=" || op == "<" || op == "<=" || op == ">" || op == ">=" || op == "&&" || op == "||") return p_.rules().truthType();
        if (op == "<<" || op == ">>") return a->isInteger() && b->isInteger() ? p_.promote(a) : nullptr;
        if (a->isArithmetic() && b->isArithmetic()) return p_.usualArithmetic(a, b);
        if ((op == "+" || op == "-") && a->isPointer() && b->isInteger()) return a->unqualified();
        return op == "+" && a->isInteger() && b->isPointer() ? b->unqualified() : nullptr;
    case SK::Cast: {
        const std::unordered_map<std::uint32_t, const Type *>::const_iterator c = p_.castTypes_.find(arm.v);
        const Type *t = c != p_.castTypes_.end() && p_.refCastTypes_.count(arm.v) == 0 && (a != nullptr || b != nullptr) ? need(s, c->second).type : nullptr;
        return t != nullptr && (t->isArithmetic() || t->isPointer()) ? t : nullptr;
    }
    default: return nullptr;
    }
}

// R5-g: why `c ? a : b` replays, or empty with `shape` its kind - [expr.cond] over its two arms typed under `s`, as the Typer
// and the lowering make it with no slot of the replay's: void, arithmetic, pointer arms of one type or a composite one.
std::string Templates::conditionalShape(syntax::NodeId id, const Substituted &s, const std::map<std::uint32_t, std::size_t> &calls,
                                        const std::map<std::uint32_t, const Type *> &members, std::string *shape) {
    const syntax::Tree &st = p_.syntaxTree_;
    bool lx = false, ly = false;
    const Type *x = st.node(id).count == 3 ? armUnder(st.child(id, 1), s, calls, members, &lx) : nullptr;
    const Type *y = st.node(id).count == 3 ? armUnder(st.child(id, 2), s, calls, members, &ly) : nullptr;
    if (x == nullptr || y == nullptr || p_.dependentType(x) || p_.dependentType(y)) {
        const bool first = x == nullptr || (y != nullptr && p_.dependentType(x));     // the census's split: the arm, by its kind
        const syntax::NodeId arm = st.child(id, first ? 1 : 2);
        const std::unordered_map<std::uint32_t, Parser::Resolved>::const_iterator r = p_.resolutions_.find(arm.v);
        return std::string("a 'conditional' with an arm no name, member, call, literal or built-in operator types under the binding; a '") +
               syntax::kindName(st.node(arm).kind) + "' arm" + ((first ? x : y) != nullptr ? " of a dependent type" :
               r != p_.resolutions_.end() && r->second.what == Parser::Resolved::Call && st.node(arm).kind != syntax::Kind::Call ? " (a class's operator)" : "");
    }
    if (x->unqualified() != y->unqualified() && (x->isArray() || x->isFunction() || y->isArray() || y->isFunction())) {
        x = p_.decayedType(x), y = p_.decayedType(y);     // [expr.cond]/6: arms of two types meet as prvalues, decayed
        lx = ly = false;
    }
    // The condition is evaluated whatever arm is taken: a temporary it builds needs no guard, so only the arms are walked.
    for (std::uint32_t k = 1; k < 3 && st.node(id).count == 3; k++)
        for (std::vector<syntax::NodeId> work(1, st.child(id, k)); !work.empty(); ) {
            const syntax::NodeId e = work.back();
            work.pop_back();
            for (std::uint32_t c = 0; c < st.node(e).count; c++) work.push_back(st.child(e, c));
            const std::unordered_map<std::uint32_t, Parser::Resolved>::const_iterator r = p_.resolutions_.find(e.v);
            bool lv = false;
            const Type *t = st.node(e).kind == syntax::Kind::Call ? armUnder(e, s, calls, members, &lv) : nullptr;
            const Type *built = t != nullptr && !lv && t->unqualified()->isStructOrUnion() ? t->unqualified() : nullptr;
            if (built == nullptr && r != p_.resolutions_.end() && r->second.what == Parser::Resolved::Temporary && r->second.type != nullptr &&
                !p_.dependentType(r->second.type))
                built = r->second.type->unqualified();
            if (built != nullptr && built->isStructOrUnion() && p_.destructorOf(built) == nullptr) continue;     // no destructor: no guard
            if ((r != p_.resolutions_.end() && r->second.what == Parser::Resolved::Temporary) || (t != nullptr && !lv && t->unqualified()->isStructOrUnion()))
                return e.v == st.child(id, k).v ? "a 'conditional' whose arm builds a class temporary, which the replay guards by the arm taken; the arm itself"
                                            : "a 'conditional' whose arm builds a class temporary, which the replay guards by the arm taken; inside the arm";
        }
    *shape = x->isVoid() && y->isVoid() ? "two void arms"
           : (x->isArithmetic() || x->isEnumeration()) && x->unqualified() == y->unqualified() ? "scalar arms of one type"
           : x->isArithmetic() && y->isArithmetic() ? "arithmetic arms by the usual conversions"
           : x->isPointer() && y->isPointer() && x->unqualified() == y->unqualified() ? "pointer arms of one type"
           : x->isPointer() && y->isPointer() && p_.compositePointer(x, y) != nullptr ? "pointer arms at their composite pointer type"
           : pointerBesideNull(st, id, x, y) != nullptr ? "a pointer arm and a null pointer constant" : "";
    if (shape->empty() && x->unqualified()->isStructOrUnion() && x->unqualified() == y->unqualified() && !(lx && ly) &&
        p_.destructorOf(x->unqualified()) == nullptr && !x->unqualified()->nonTrivialCopy())
        *shape = "class arms of one class, a prvalue among them, copied as bytes";
    if (!shape->empty()) return std::string();
    if (x->isPointer() && y->isPointer()) return "a 'conditional' of pointer arms of two types with no composite pointer type ([expr.cond]/6)";
    if (x->unqualified()->isStructOrUnion() && x->unqualified() == y->unqualified())
        return lx && ly ? "a 'conditional' of two lvalues of one class, whose use the made path does not yet hold apart from a copy"
                        : "a 'conditional' of a class prvalue arm, which the replay builds in a slot of its own";
    if (x->unqualified()->isStructOrUnion() || y->unqualified()->isStructOrUnion())
        return "a 'conditional' of class arms of two types or a class and a scalar, which [expr.cond]/3 converts";
    if (x->isVoid() || y->isVoid()) return "a 'conditional' of a void and a value";
    if (x->isArray() || y->isArray() || x->isFunction() || y->isFunction())
        return "a 'conditional' of an array or function arm and another type, which [expr.cond]/6 decays";
    if (x->isPointer() || y->isPointer()) return "a 'conditional' of a pointer and a scalar that is no null pointer constant";
    return "a 'conditional' of an enumeration and another type, or a scalar beside a member pointer or nullptr_t";
}

// R5-l's census: a refused `sizeof`, word or string literal by its form - the split its slice's counts are read by.
std::string Templates::literalShape(syntax::NodeId id) const {
    const syntax::Node n = p_.syntaxTree_.node(id);
    const std::string &t = p_.syntaxTree_.text(id);
    if (n.kind == syntax::Kind::WordLit) return t == "nullptr" ? "; nullptr" : t == "true" || t == "false" ? "; true or false" : "; another word";
    if (n.kind != syntax::Kind::Sizeof) return std::string();
    if (t.compare(0, 9, "sizeof...") == 0) return "; a pack's size";
    if (t.compare(0, 6, "sizeof") != 0) return "; " + t.substr(0, t.find_first_of("( "));
    if (p_.sizeofTypes_.count(id.v) != 0) return "; of a dependent type or expression";
    return p_.keywordValues_.count(id.v) != 0 ? "; of a type the read folded" : "; with no type recorded";
}

// R5-l: a read's dependent `sizeof`'s type under `s` (one the binding has made: Keyed) when complete and no array.
const Type *Templates::sizedUnder(const Substituted &s, syntax::NodeId id) const {
    const std::unordered_map<std::uint32_t, const Type *>::const_iterator z = p_.sizeofTypes_.find(id.v);
    if (z == p_.sizeofTypes_.end() || p_.syntaxTree_.text(id).compare(0, 9, "sizeof...") == 0) return nullptr;
    for (const Type *a = z->second; a != nullptr && (a->isArray() || a->isReference()); a = a->isArray() ? a->pointee() : a->referent())
        if (a->isArray()) return nullptr;     // a bound the read may hold as a value, not as the parameter's
    const Type *m = substitute(s, z->second, Keyed).type;
    return m == nullptr || p_.dependentType(m) || !m->isComplete() || m->isFunction() || m->isVoid() ? nullptr : m;
}

std::string Templates::substShape(syntax::NodeId body, const Substituted &s, std::map<std::uint32_t, std::size_t> *calls,
                                  std::map<std::uint32_t, const Type *> *members, std::map<std::uint32_t, std::pair<std::string, const Type *> > *assigns,
                                  std::vector<syntax::NodeId> *requests, std::map<std::uint32_t, Deleted> *deletes,
                                  std::map<std::uint32_t, std::size_t> *addresses) {
    typedef syntax::Kind Kind;
    std::vector<std::uint32_t> assigned;      // the class-typed members an assignment below calls operator= over
    std::vector<std::string> conditionals;    // R5-g: each `?:` made, by its shape, counted once the body passes
    // `f(x)` the read resolved with no `this` where the bound class declares a member function `f`: a static member.
    const Type *const madeClass = madeIn(s.from, s.to);
    const Type *const initClass = madeClass != nullptr ? madeClass : bodyOwner_;     // a mem-initializer's: an ordinary class's member template's is its own
    const auto staticOfBound = [&](syntax::NodeId call) {
        const std::string &f = p_.syntaxTree_.text(p_.syntaxTree_.child(call, 0));
        return madeClass != nullptr && madeClass->isStructOrUnion() && p_.syntaxTree_.node(p_.syntaxTree_.child(call, 0)).kind == Kind::Name &&
               f.find_first_of(":<") == std::string::npos && p_.lookup_.overloadsOf(madeClass->tag() + "::" + f) != nullptr;
    };
    // `nodeValue(n)`: resolved by the read, dependent by what its callee returns alone - no argument nor its name is (R5-c).
    const auto byReturnOnly = [&](syntax::NodeId call) {
        const syntax::Tree &st = p_.syntaxTree_;
        const std::unordered_map<std::uint32_t, Parser::Resolved>::const_iterator r = p_.resolutions_.find(call.v);
        bool plain = st.node(call).count != 0 && (st.node(st.child(call, 0)).marks & syntax::DependentName) == 0;
        for (std::uint32_t c = 1; plain && c < st.node(call).count; c++)
            plain = (st.node(st.child(call, c)).marks & (syntax::TypeDependent | syntax::DependentName)) == 0;
        return plain && r != p_.resolutions_.end() && r->second.what == Parser::Resolved::Call && r->second.type != nullptr &&
               r->second.type->isFunction() && !r->second.hasThis && !r->second.indirect;
    };
    std::vector<std::uint32_t> scoped;     // `order::less(x)`: scopedCall's, asked once the walk has recorded its arguments' calls
    std::vector<std::uint32_t> functors;   // R5-c step 22: `h_(G::get(x))`, functorCall's once the scoped calls it is passed are asked
    std::vector<std::uint32_t> pointerCalls;     // `o.fp(x)`: pointerCallee's, whose read record is no record
    std::vector<std::uint32_t> heldMembers;     // R5: `place(K::get(v), &p)`, dependentMemberCall's once the same are asked
    std::vector<std::uint32_t> results;    // R5-c step 25: `f().m(x)`, memberCallOn's once f() is chosen
    std::set<std::uint32_t> resultCallees;     // their `.m`
    std::vector<std::uint32_t> owned;      // R5-e: a class local over the parameters, its constructor asked once its arguments' calls are
    std::vector<std::uint32_t> assignedCalls;     // `c = controlOf(e.ins)`: its operator= asked once the call is chosen
    std::vector<std::uint32_t> memberResults;     // `s[k].dir.ends()`: a member call on f()'s data member, once f() is chosen
    std::vector<std::uint32_t> elided;     // a local of a fixed class from a dependent call, the call's result once it is chosen
    std::vector<std::uint32_t> resultMembers;  // R5-b: `f().m` or `f()->m` of a data member, asked once f() is chosen
    std::vector<std::uint32_t> memberOperators;     // `s[j].label == t`: its operator asked once `s[j]` is chosen
    std::vector<std::uint32_t> resultAssigns;     // `e.s = r.v[i].s`: its operator= asked once `r.v[i]` is chosen
    std::vector<std::uint32_t> elementOperators;    // `a[i] == b[i]` of a struct: its operator asked once each operator[] is chosen
    const auto resultOf = [&](syntax::NodeId member) {     // `f().m`'s `f()`, past parentheses
        syntax::NodeId o = p_.syntaxTree_.node(member).count == 1 ? p_.syntaxTree_.child(member, 0) : syntax::NodeId();
        while (o.valid() && p_.syntaxTree_.node(o).kind == Kind::Paren && p_.syntaxTree_.node(o).count == 1) o = p_.syntaxTree_.child(o, 0);
        const bool element = o.valid() && p_.syntaxTree_.node(o).kind == Kind::Subscript &&
                             ((needing_ != nullptr && overReadObject(o, s) != nullptr) ||     // `r.v[i].m`: the operator[] memberOperand's
                              (p_.syntaxTree_.node(o).count == 2 && p_.resolutions_.count(o.v) == 0 && memberOperand(p_.syntaxTree_.child(o, 0), s) != nullptr));
        return o.valid() && (p_.syntaxTree_.node(o).kind == Kind::Call || element) ? o : syntax::NodeId();
    };
    const auto resultMember = [&](syntax::NodeId at) {     // `s[j].label`: a data member of resultOf's object, by `.`
        while (p_.syntaxTree_.node(at).kind == Kind::Paren && p_.syntaxTree_.node(at).count == 1) at = p_.syntaxTree_.child(at, 0);
        return p_.syntaxTree_.node(at).kind == Kind::Member && p_.syntaxTree_.text(at).compare(0, 1, ".") == 0 && resultOf(at).valid();
    };
    const bool classBound = classBoundIn(s.to);
    // Pass 1 the shapes the slice covers; pass 2 what the read records apart from any replay, refused at parse time (m82g).
    std::set<std::uint32_t> argsFirst;     // R5-c step 14: pass 1 takes a call after its arguments, before its callee
    std::unordered_map<std::uint32_t, syntax::NodeId> up;     // each node's parent, set as the walk pushes it
    // R5-d step 4: a class-typed member reached, not copied - `&o.m`, or `return o.m;` by a reference to its class.
    const auto reachedOnly = [&](syntax::NodeId at, const Type *m, bool constObject) {
        syntax::NodeId was = at;
        std::unordered_map<std::uint32_t, syntax::NodeId>::const_iterator u = up.find(at.v);
        while (u != up.end() && p_.syntaxTree_.node(u->second).kind == Kind::Paren) was = u->second, u = up.find(u->second.v);
        if (u == up.end() || !m->unqualified()->isStructOrUnion() || !m->unqualified()->isComplete()) return false;
        const syntax::Node pn = p_.syntaxTree_.node(u->second);
        if (pn.kind == Kind::Unary) return p_.syntaxTree_.text(u->second) == "&";
        if (pn.kind == Kind::For && pn.count == 3 && p_.syntaxTree_.child(u->second, 0).v == was.v &&
            p_.syntaxTree_.node(p_.syntaxTree_.child(u->second, 1)).kind == Kind::Var)
            return true;     // `for (x : o.m)`: [stmt.ranged]/1 binds `auto &&__range = o.m`
        const Type *rt = bodyReturns_;
        return pn.kind == Kind::Return && rt != nullptr && !p_.dependentType(rt) && rt->isReference() && !rt->isRValueReference() &&
               rt->referent()->unqualified() == m->unqualified() && (rt->referent()->isConst() || !(constObject || m->isConst()));
    };
    // R5-d step 5: a class-typed member as a call's argument, asked of the parameter once the calls are chosen.
    std::set<std::uint32_t> operands;     // a Binary boundOperator took over a member of a class (memberOperand)
    std::vector<std::pair<std::uint32_t, std::uint32_t> > passed;     // the call and the argument's index in it
    std::vector<std::pair<const Type *, bool> > passedTypes;          // the member's type and whether its object is const
    const auto argumentOf = [&](syntax::NodeId at, std::uint32_t *index) {
        syntax::NodeId was = at, call;
        std::unordered_map<std::uint32_t, syntax::NodeId>::const_iterator u = up.find(at.v);
        while (u != up.end() && p_.syntaxTree_.node(u->second).kind == Kind::Paren) was = u->second, u = up.find(u->second.v);
        for (std::uint32_t c = 1; u != up.end() && p_.syntaxTree_.node(u->second).kind == Kind::Call && c < p_.syntaxTree_.node(u->second).count; c++)
            if (p_.syntaxTree_.child(u->second, c).v == was.v) *index = c - 1, call = u->second;
        for (std::uint32_t c = 0; u != up.end() && p_.syntaxTree_.node(u->second).kind == Kind::Var && c < p_.syntaxTree_.node(u->second).count; c++)
            if (p_.syntaxTree_.child(u->second, c).v == was.v) *index = c, call = u->second;     // `lock_guard<mutex> h(this->m_)`: its constructor's
        for (std::uint32_t c = 0; u != up.end() && operands.count(u->second.v) != 0 && c < 2; c++)
            if (p_.syntaxTree_.child(u->second, c).v == was.v) {     // `a.first < b.first`: its operator's, a member's object its this
                const bool member = members->count(u->second.v) != 0;
                *index = !member ? c : c == 0 ? Passed::ByThis : c - 1, call = u->second;
            }
        if (u != up.end() && p_.syntaxTree_.node(u->second).kind == Kind::Subscript && p_.syntaxTree_.node(u->second).count == 2 &&
            p_.syntaxTree_.child(u->second, 1).v == was.v)
            *index = 0, call = u->second;     // `at[e.label]`: its operator[]'s
        if (u != up.end() && p_.syntaxTree_.node(u->second).kind == Kind::Subscript && p_.syntaxTree_.node(u->second).count == 2 &&
            p_.syntaxTree_.child(u->second, 0).v == was.v && members->count(u->second.v) != 0)
            *index = Passed::ByThis, call = u->second;     // `f.effects[k]`: its operator[]'s this
        return call;
    };
    for (int pass = 1; pass <= 2; pass++)
    for (std::vector<syntax::NodeId> work(1, body); !work.empty(); ) {
        const syntax::NodeId id = work.back();
        work.pop_back();
        const syntax::Node n = p_.syntaxTree_.node(id);       // a copy: a reference to `Node` reads as Ast residue
        const bool call1 = pass == 1 && n.kind == Kind::Call, deferred = call1 && argsFirst.insert(id.v).second;
        if (deferred) work.push_back(id);
        // A lambda's call operator is a body of its own (memberShape's closures), no part of this one.
        const std::uint32_t from = deferred ? 1 : 0, to = n.kind == Kind::Lambda ? 0 : call1 && !deferred ? std::min<std::uint32_t>(1, n.count) : n.count;
        for (std::uint32_t c = from; c < to; c++) work.push_back(p_.syntaxTree_.child(id, c)), up[p_.syntaxTree_.child(id, c).v] = id;
        if (deferred) continue;
        if ((n.marks & syntax::Unfound) != 0) return "a name no scope declares";
        if (n.kind == Kind::Var && p_.declaredLocals_.count(id.v) != 0 && !p_.declaredLocals_.at(id.v).staticName.empty())
            return "a static local, its object the read's under the pattern's name, which the replay defines under its own";     // [stmt.dcl]/4
        if (pass == 1 && (n.marks & (syntax::TypeDependent | syntax::DependentName)) == 0)
            for (const std::string &read : readChosen(id))
                if (functionOf(read) == p_.lookup_.functions_.size()) return "a construct the read bound to a specialization not made, which the replay asks for";
        if (pass == 1) {
            // A bound class is reached, never copied: no operator, assignment or return over its object, no local of a class by value.
            const bool op = n.kind == Kind::Binary || n.kind == Kind::Assign || n.kind == Kind::Postfix || n.kind == Kind::Return ||
                            (n.kind == Kind::Unary && p_.syntaxTree_.text(id) != "&");
            const bool ofResult = n.kind == Kind::Binary && n.count == 2 &&
                                  (resultMember(p_.syntaxTree_.child(id, 0)) || resultMember(p_.syntaxTree_.child(id, 1)));     // asked after the walk
            const bool named = n.kind == Kind::Binary && n.count == 2 && !ofResult && (boundObject(p_.syntaxTree_.child(id, 0), s, classBound) ||
                                                                          boundObject(p_.syntaxTree_.child(id, 1), s, classBound) ||
                                                                          memberOperand(p_.syntaxTree_.child(id, 0), s) != nullptr ||
                                                                          memberOperand(p_.syntaxTree_.child(id, 1), s) != nullptr);
            const std::string &spelt = p_.syntaxTree_.text(id);
            // R5 (m8r5k25): `r += b`, a compound assignment over a class lvalue - its operator as a binary one's (boundOperator).
            const bool compound = n.kind == Kind::Assign && n.count == 2 && spelt != "=" && boundObject(p_.syntaxTree_.child(id, 0), s, classBound);
            if (n.kind == Kind::Assign && n.count == 2 && spelt == "=" && resultMember(p_.syntaxTree_.child(id, 1))) {
                resultAssigns.push_back(id.v);
                continue;
            }
            const bool pair = !named && prvaluePair(id, s) != nullptr, binary = named || pair || compound;     // prvaluePair asks Binary itself
            const bool deref = n.count == 1 && ((n.kind == Kind::Unary && (spelt == "*" || spelt == "++" || spelt == "--")) ||
                                                (n.kind == Kind::Postfix && (spelt == "++" || spelt == "--"))) &&
                               boundObject(p_.syntaxTree_.child(id, 0), s, classBound);
            const bool negated = n.kind == Kind::Unary && n.count == 1 && spelt == "!" && boundObject(p_.syntaxTree_.child(id, 0), s, classBound);
            const Type *given = nullptr;     // `return (*this)[i];` of the reference its own operator[] gives
            const std::string own = n.kind == Kind::Return && n.count == 1 && bodyReturns_ != nullptr && bodyReturns_->isReference()
                                    ? ownSubscript(p_.syntaxTree_.child(id, 0), s, calls, members, &given) : std::string("-");
            if (own != "-" && !own.empty()) return "an operator, an assignment or a return over a class's object; " + own;
            std::string why = n.kind == Kind::Assign && !compound ? boundAssign(id, s, classBound, assigns, &assignedCalls)
                            : binary ? boundOperator(id, s, classBound, calls, members)
                            : deref ? boundUnary(id, s, classBound, calls, members)
                            : negated ? notConverted(id, s)     // m8r5k37: `!a` by a's conversion function
                            : n.kind == Kind::Return && n.count == 1 ? (own.empty() && given == bodyReturns_ ? std::string()
                                                                       : boundReturn(p_.syntaxTree_.child(id, 0), s, classBound, id)) : std::string("-");
            if (!binary && n.kind == Kind::Binary && (why = derefDeduced(id, s, classBound)) == DeducedCall) {     // `*i == *j`: asked once made
                requests->push_back(id);
                continue;
            }
            if (!binary && n.kind == Kind::Binary && !why.empty())
                return "an operator, an assignment or a return over a class's object; " + why;
            if (!binary && n.kind == Kind::Binary) why = "-";
            if (binary && why == DeducedCall) {     // requestCall asks its template
                requests->push_back(id);
                why.clear();
            }
            if (ofResult && !binary) {
                memberOperators.push_back(id.v);
                continue;
            }
            if (named && why.empty()) operands.insert(id.v);
            if (!binary && n.kind == Kind::Binary && n.count == 2 && why == "-" &&
                (classElement(p_.syntaxTree_.child(id, 0), s, *calls) != nullptr || classElement(p_.syntaxTree_.child(id, 1), s, *calls) != nullptr)) {
                elementOperators.push_back(id.v);
                continue;
            }
            if ((deref || pair || compound || negated) && !why.empty()) return "an operator, an assignment or a return over a class's object; " + why;     // their own
            for (std::uint32_t c = 0; op && !why.empty() && c < n.count; c++)
                if (boundObject(p_.syntaxTree_.child(id, c), s, classBound) ||
                    (classDeref(p_.syntaxTree_.child(id, c), s) && !scalarElement(p_.syntaxTree_.child(id, c), s, *calls)))
                    return "an operator, an assignment or a return over a class's object; " + operatorShape(id, p_.syntaxTree_.child(id, c), s);
            const std::unordered_map<std::uint32_t, const Type *>::const_iterator v =
                n.kind == Kind::Var ? p_.declaredTypes_.find(id.v) : p_.declaredTypes_.end();
            const Type *by = v != p_.declaredTypes_.end() ? need(s, v->second).type : nullptr;
            if (by != nullptr && p_.dependentType(by) && autoVarType(id, s, false) != nullptr) by = autoVarType(id, s, false);     // m8r5k47
            // `const B &r = t`, B a base of the bound class at a nonzero offset: the replay's conversion lays a `.bp` slot the read does not.
            const Type *at = by != nullptr && (by->isReference() || by->isPointer()) ? (by->isReference() ? by->referent() : by->pointee())->unqualified() : nullptr;
            for (std::size_t q = 0; at != nullptr && at->isStructOrUnion() && q < s.to.size(); q++)
                for (std::size_t k = 0; boundTo(s.to[q])->isStructOrUnion() && k < boundTo(s.to[q])->bases().size(); k++)
                    if (boundTo(s.to[q])->bases()[k].type->unqualified() == at && boundTo(s.to[q])->bases()[k].offset != 0) return "a reference or pointer to a bound class's base at a nonzero offset, whose conversion the replay lays a slot for";
            const bool array = by != nullptr && by->isArray();
            while (by != nullptr && by->isArray()) by = by->pointee();
            // `auto f = [&](...) {...};`: its closure built in the local's slot from the lambda's facts, by no constructor
            if (by != nullptr && !array && n.count == 1 && p_.syntaxTree_.node(p_.syntaxTree_.child(id, 0)).kind == Kind::Lambda && readLocalMade(s, v->second))
                by = nullptr;
            // `const std::vector<int> s = succBlocks(b);`: the read built the local as the call's result ([class.copy]/31), as Typer::elidedInto asks
            const std::unordered_map<std::uint32_t, Parser::CallSlots>::const_iterator slots =
                n.kind == Kind::Var && n.count == 1 ? p_.callSlots_.find(p_.syntaxTree_.child(id, 0).v) : p_.callSlots_.end();
            const bool readElided = by != nullptr && !array && by->unqualified()->isStructOrUnion() && !p_.dependentType(by) && slots != p_.callSlots_.end() &&
                                    p_.syntaxTree_.node(p_.syntaxTree_.child(id, 0)).kind == Kind::Call && p_.declaredLocals_.count(id.v) != 0 &&
                                    slots->second.result != 0 && slots->second.result == p_.declaredLocals_.at(id.v).offset;
            // R5 step 32: a class the read named itself (`std::string s;` under T = a class): its constructor and destructor are the read's.
            // R5-e: one over the parameters (`T x(a)`, `Vec<T> out;`) is built by the constructor the binding chooses (ownedLocal, below).
            if (readElided) {
                elided.push_back(id.v);
            } else if (by != nullptr && by->unqualified()->isStructOrUnion() && (overRead(v->second) || overRead(s, v->second))) {
                const auto dl = p_.declaredLocals_.find(id.v);
                const bool param = dl != p_.declaredLocals_.end() && dl->second.isParameter;
                const std::string why = dl == p_.declaredLocals_.end() ? std::string("a declarator the read recorded no local for")
                                                                        : ownedShape(id, by->unqualified(), array, param);
                if (!why.empty()) return "a local or a parameter of a class by value, which its constructor builds: " + why;
                if (!param) owned.push_back(id.v);
            } else if (by != nullptr && !array && by->unqualified()->isStructOrUnion() && !p_.dependentType(by) && n.count == 1 &&
                       p_.syntaxTree_.node(p_.syntaxTree_.child(id, 0)).kind == Kind::Call && p_.localBuilt_.count(id.v) != 0 &&
                       p_.localBuilt_.at(id.v).symbol.compare(0, 9, "$pattern$") == 0) {
                elided.push_back(id.v);     // `const Control c = controlOf(e.ins)`: the read's guess at a constructor, asked once the call is chosen
            } else if (by != nullptr && !array && by->unqualified()->isStructOrUnion() && !p_.dependentType(by) && p_.localBuilt_.count(id.v) != 0 &&
                       p_.localBuilt_.at(id.v).symbol.compare(0, 9, "$pattern$") == 0) {
                // `Holder h(g, k)` over a dependent `g`: the read's guess at the constructor, chosen under the binding (ownedLocal)
                const auto dl = p_.declaredLocals_.find(id.v);
                const std::string why = dl == p_.declaredLocals_.end() || dl->second.isParameter ? std::string("a declarator the read recorded no local for")
                                                                                              : ownedShape(id, by->unqualified(), false, false);
                if (!why.empty()) return "a local of a class over the parameters, which the read's guess at its constructor builds: " + why;
                owned.push_back(id.v);
            }
        }
        if (pass == 1) {
            switch (n.kind) {
            case Kind::Member: {
                // The read records no member of a bound class: the Typer makes it from the class (Typer::boundMember), as the replay's.
                const std::string &t = p_.syntaxTree_.text(id);
                const bool arrow = t.compare(0, 2, "->") == 0;
                const std::string name = t.substr(arrow ? 2 : 1);
                if (p_.resolutions_.count(id.v) != 0 || calls->count(id.v) != 0 || resultCallees.count(id.v) != 0) continue;     // a member call's callee
                bool heldCallee = false;     // a bound member call held for its argument's call (heldUnchosen): castsAfter's
                for (std::size_t q = 0; castsHeld_ != nullptr && q < castsHeld_->size(); q++)
                    heldCallee = heldCallee || (p_.syntaxTree_.node(syntax::NodeId((*castsHeld_)[q])).kind == Kind::Call &&
                                                p_.syntaxTree_.child(syntax::NodeId((*castsHeld_)[q]), 0).v == id.v);
                if (heldCallee) continue;
                syntax::NodeId inner;
                const Type *c = boundObjectClass(id, s);
                const Type *element = nullptr;     // `(*this)[i].~T()`: the element its own operator[] gives
                if (c == nullptr && !name.empty() && name[0] == '~' && !arrow && n.count == 1) {
                    const std::string why = ownSubscript(p_.syntaxTree_.child(id, 0), s, calls, members, &element);
                    if (why != "-" && !why.empty()) return why;
                    if (element != nullptr && element->isReference() && !element->isRValueReference()) c = element->referent();
                }
                if (!name.empty() && name[0] == '~' && c != nullptr) {     // R5-b: `p[i].~T()`, which the lowering's pseudoDestructor makes
                    const Type *d = c->unqualified();
                    if (d->isScalar() || (d->isStructOrUnion() && d->isComplete() && !d->hasDestructor())) continue;
                    const std::string why = boundDestructor(id, d, s, calls, members);
                    if (!why.empty()) return why;
                    continue;
                }
                const Type *self = c == nullptr ? thisObjectClass(id, s) : nullptr;     // through `this`: its own members at any access
                if (self != nullptr) c = self;
                if (c == nullptr && (c = memberObjectClass(id, s, &inner)) != nullptr) assigned.push_back(inner.v);     // reached, not copied
                if (c == nullptr) c = castObjectClass(id, s);
                if (c == nullptr) c = namedObjectClass(id, s);
                if (c == nullptr) c = arrowObjectClass(id, s);
                if (c == nullptr && resultOf(id).valid()) { resultMembers.push_back(id.v); continue; }
                if (c == nullptr || name.empty() || name.find_first_of(":~< ") != std::string::npos || c->unqualified()->findMember(name) == nullptr)
                    return std::string("a member that is no data member of a bound class reached by name; its object ") + memberObjectShape(id, s);
                const Member &m = *c->unqualified()->findMember(name);
                const Type *e = m.type;
                while (e != nullptr && e->isArray()) e = e->pointee();
                if (m.access != Access::Public && self == nullptr && !p_.accessibleIn(madeClass, std::string(), c, m))     // S8b: asked of the made class
                    return std::string("a bound class's member other than public, whose access the replay checks; ") + accessShape(m, c, madeClass);
                std::uint32_t index = 0;
                const syntax::NodeId call = e == nullptr || e->isScalar() ? syntax::NodeId() : argumentOf(id, &index);
                const std::unordered_map<std::uint32_t, syntax::NodeId>::const_iterator via = up.find(id.v);     // `e.dir.begins()`: the call's object
                const std::unordered_map<std::uint32_t, syntax::NodeId>::const_iterator caller = via != up.end() ? up.find(via->second.v) : up.end();
                const bool calledOn = caller != up.end() && p_.syntaxTree_.node(via->second).kind == Kind::Member && p_.syntaxTree_.node(caller->second).kind == Kind::Call &&
                                      p_.syntaxTree_.child(caller->second, 0).v == via->second.v && calls->count(caller->second.v) != 0;
                if (e == nullptr || (!e->isScalar() && std::find(assigned.begin(), assigned.end(), id.v) == assigned.end() &&
                                     !reachedOnly(id, m.type, c->isConst()) && !call.valid() && !calledOn))
                    return "a bound class's member other than a scalar or an array of one, which an operator over it would copy";
                if (call.valid() && std::find(assigned.begin(), assigned.end(), id.v) == assigned.end() && !reachedOnly(id, m.type, c->isConst())) {
                    passed.push_back(std::make_pair(call.v, index));
                    passedTypes.push_back(std::make_pair(m.type, c->isConst()));
                }
                if (m.inVirtualBase != nullptr || m.anonUnion != nullptr || m.ambiguous)
                    return "a bound class's member in a virtual base, an anonymous union or two bases, which the replay reaches apart";
                continue;
            }
            case Kind::Assign: {
                // `a.m = b.m` of a class-typed member: the operator= the replay's assignValue calls (copyAssignFor), or its bytes.
                const Type *to[2] = { nullptr, nullptr };
                bool scalar = false;
                for (std::uint32_t c = 0; c < 2 && n.count == 2; c++) {
                    const syntax::NodeId o = p_.syntaxTree_.child(id, c);
                    const std::string &t = p_.syntaxTree_.text(o);
                    const Type *k = p_.syntaxTree_.node(o).kind == Kind::Member ? boundObjectClass(o, s) : nullptr;
                    const std::string name = k != nullptr && t.size() > 1 ? t.substr(t.compare(0, 2, "->") == 0 ? 2 : 1) : std::string();
                    const Member *m = k != nullptr && !name.empty() ? k->unqualified()->findMember(name) : nullptr;
                    if (m != nullptr && m->type->unqualified()->isStructOrUnion()) to[c] = k->isConst() ? p_.types_.withConst(m->type) : m->type;
                    scalar = scalar || (c == 1 && ((m != nullptr && m->type->isScalar()) || scalarLocal(o, s) != nullptr));
                }
                // `held.str = r.raw`: a class the read fixed, given a scalar only the binding types - its operator= is the replay's to choose
                if (scalar && to[0] == nullptr && p_.syntaxTree_.text(id) == "=" && p_.resolutions_.count(id.v) == 0 &&
                    fixedLvalueClass(p_.syntaxTree_.child(id, 0)) != nullptr)
                    return "an assignment to a class the read fixed of a scalar the binding types, whose operator= the replay chooses";
                if (to[0] == nullptr && to[1] == nullptr) continue;
                if (to[0] == nullptr && n.count == 2) to[0] = fixedLvalueClass(p_.syntaxTree_.child(id, 0));     // `out.m = b.m`, out fixed
                if (p_.syntaxTree_.text(id) != "=" || to[0] == nullptr || to[1] == nullptr || to[0]->unqualified() != to[1]->unqualified() ||
                    to[0]->isConst())
                    return "an assignment over a bound class's class-typed member other than `a.m = b.m` of one class, which the replay converts";
                const Type *cls = to[0]->unqualified();
                const Signature *op = p_.copyAssignFor(cls, false);     // an lvalue member is copied
                if (op != nullptr && (op->access != Access::Public || op->deleted || op->params.empty()))
                    return "a class-typed member's operator= other than public, which the replay checks";
                if (op != nullptr) (*assigns)[p_.syntaxTree_.child(id, 1).v] = std::make_pair(op->symbol, p_.assignCallType(cls, *op));
                assigned.push_back(p_.syntaxTree_.child(id, 0).v), assigned.push_back(p_.syntaxTree_.child(id, 1).v);
                continue;
            }
            case Kind::IntLit: case Kind::FloatLit: case Kind::CharLit: case Kind::Name: case Kind::Unary: case Kind::Postfix:
            case Kind::Subscript: {     // R5 (m8r5e40): `a[i]` of a class the read named over its parameter: operator[], chosen (m8r5e64)
                const Type *element = nullptr;
                const std::string own = n.kind == Kind::Subscript ? ownSubscript(id, s, calls, members, &element) : std::string("-");
                if (own != "-") {
                    if (!own.empty()) return own;
                    syntax::NodeId at = id;
                    std::unordered_map<std::uint32_t, syntax::NodeId>::const_iterator u = up.find(at.v);
                    while (u != up.end() && p_.syntaxTree_.node(u->second).kind == Kind::Paren) at = u->second, u = up.find(at.v);
                    const Kind pk = u != up.end() ? p_.syntaxTree_.node(u->second).kind : Kind::Null;
                    const bool kept = pk == Kind::Return || (pk == Kind::Member && p_.syntaxTree_.text(u->second).compare(0, 2, ".~") == 0);
                    if (!kept && !(element->isReference() ? element->referent() : element)->unqualified()->isScalar())
                        return "a subscript of its own class through *this, its element a class, whose operators the replay chooses";
                    continue;
                }
                const Type *over = n.kind == Kind::Subscript && needing_ != nullptr ? overReadObject(id, s) : nullptr;
                if (over == nullptr && n.kind == Kind::Subscript && p_.resolutions_.count(id.v) == 0)     // `at[e.v]`: chosen at the instantiation
                    over = localSubscriptObject(id);
                if (over == nullptr && n.kind == Kind::Subscript && n.count == 2 && p_.resolutions_.count(id.v) == 0)
                    over = memberOperand(p_.syntaxTree_.child(id, 0), s);     // `f.effects[k]`: a bound class's member, its operator[]'s this
                if (over != nullptr) {     // [over.sub]: `a.operator[](i)`, as memberCallOn ranks `a.size()`
                    const Type *full = nullptr;
                    std::size_t chosen = 0;
                    const std::string why = memberCallOn(id, s, *calls, over, "operator[]", &chosen, &full);
                    if (!why.empty()) return why + "; its callee operator[] of a class the read named over its parameter";
                    if (full == nullptr) return "a subscript of a class the read named over its parameter, whose operator[] is static";
                    const Type *rt = p_.lookup_.functions_[chosen].returns;     // `a[i] == b[i]` of strings: the element's operators, unchosen
                    std::unordered_map<std::uint32_t, syntax::NodeId>::const_iterator u = up.find(id.v);
                    while (u != up.end() && p_.syntaxTree_.node(u->second).kind == Kind::Paren) u = up.find(u->second.v);
                    const bool reached = u != up.end() && p_.syntaxTree_.node(u->second).kind == Kind::Member &&     // `a[i].m`: the element's member
                                         p_.syntaxTree_.text(u->second).compare(0, 1, ".") == 0 && rt->isReference() && !rt->isRValueReference();
                    const std::unordered_map<std::uint32_t, const Type *>::const_iterator dv =
                        u != up.end() && p_.syntaxTree_.node(u->second).kind == Kind::Var ? p_.declaredTypes_.find(u->second.v) : p_.declaredTypes_.end();
                    const Type *ref = dv != p_.declaredTypes_.end() ? need(s, dv->second).type : nullptr;
                    const bool named = ref != nullptr && ref->isReference() && !ref->isRValueReference() && rt->isReference() && !rt->isRValueReference() &&
                                       ref->referent()->unqualified() == rt->referent()->unqualified() && (ref->referent()->isConst() || !rt->referent()->isConst());
                    const bool operand = u != up.end() && std::find(elementOperators.begin(), elementOperators.end(), u->second.v) != elementOperators.end();
                    const bool arrowed = u != up.end() && p_.syntaxTree_.node(u->second).kind == Kind::Member &&     // `a[i]->f()`: its operator->, asked once chosen
                                         p_.syntaxTree_.text(u->second).compare(0, 2, "->") == 0 && rt->isReference() && !rt->isRValueReference() &&
                                         rt->referent()->unqualified()->isStructOrUnion() &&
                                         p_.lookup_.findMemberOwner(rt->referent()->unqualified(), "operator->") == rt->referent()->unqualified();
                    if (!reached && !named && !operand && !arrowed && !(rt->isReference() ? rt->referent() : rt)->unqualified()->isScalar())     // `const E &e = s[k]`: bound, not copied
                        return "a subscript of a class the read named over its parameter, its element a class, whose operators the replay chooses";
                    (*calls)[id.v] = chosen, (*members)[id.v] = full;
                    continue;
                }
                syntax::NodeId o = n.count == 2 ? p_.syntaxTree_.child(id, 0) : syntax::NodeId();
                while (o.valid() && p_.syntaxTree_.node(o).kind == Kind::Paren && p_.syntaxTree_.node(o).count == 1) o = p_.syntaxTree_.child(o, 0);
                const std::unordered_map<std::uint32_t, Parser::Resolved>::const_iterator r = o.valid() ? p_.resolutions_.find(o.v) : p_.resolutions_.end();
                const Type *rt = r != p_.resolutions_.end() && p_.syntaxTree_.node(o).kind == Kind::Name ? r->second.type : nullptr;
                const Type *e = rt != nullptr && rt->isReference() ? rt->referent()->unqualified() : rt != nullptr ? rt->unqualified() : nullptr;
                if (e != nullptr && p_.dependentType(rt) && e->isStructOrUnion() && e->tag().find('<') != std::string::npos)
                    return "a subscript of a class the read named over its parameter, whose operator[] the replay chooses";
                continue;
            }
            case Kind::Binary: case Kind::Conditional: case Kind::Comma: case Kind::Paren: case Kind::This:
            case Kind::Block: case Kind::ExprStmt: case Kind::DeclStmt: case Kind::Return: case Kind::If: case Kind::While:
            case Kind::Do: case Kind::For: case Kind::Break: case Kind::Continue: case Kind::Null: case Kind::Var: case Kind::Function:
                continue;
            case Kind::Call: {
                std::size_t chosen = 0;
                const syntax::NodeId callee = n.count != 0 ? p_.syntaxTree_.child(id, 0) : syntax::NodeId();
                if ((nondependentCall(id).empty() || byReturnOnly(id)) && staticOfBound(id)) {
                    // The made class's own static member of the read's signature under the binding: never the read symbol (one specialization's).
                    const Type *ft = substitute(s, p_.resolutions_.at(id.v).type).type;
                    const std::vector<std::size_t> &set = *p_.lookup_.overloadsOf(madeClass->tag() + "::" + p_.syntaxTree_.text(callee));
                    std::size_t k = 0;
                    while (ft != nullptr && !p_.dependentType(ft) && k < set.size() &&
                           (!p_.lookup_.functions_[set[k]].isStaticMember || p_.lookup_.functions_[set[k]].params != ft->params() ||
                            p_.lookup_.functions_[set[k]].returns != ft->returns() || p_.lookup_.functions_[set[k]].variadic)) k++;
                    if (ft == nullptr || p_.dependentType(ft) || k == set.size() || n.count != ft->params().size() + 1)
                        return "a static member function of the bound class called by name, which the made class declares with no signature the read's is under the binding, or with a default";
                    (*calls)[id.v] = (*calls)[callee.v] = set[k];
                    continue;
                }
                if (nondependentCall(id).empty()) continue;
                if (ownMemberTemplates(id) != nullptr) { requests->push_back(id); continue; }
                if (callee.valid() && p_.scopedCallees_.count(callee.v) != 0) { scoped.push_back(id.v); continue; }
                if (functorCallee(callee, s)) {
                    if (overScopedCall(id)) { functors.push_back(id.v); continue; }
                    const Type *full = nullptr;
                    const std::string why = functorCall(id, s, *calls, &chosen, &full);
                    if (!why.empty()) return why + "; its callee " + calleeShape(id, s);
                    (*calls)[id.v] = chosen;
                    if (full != nullptr) (*members)[id.v] = full;     // a static one has no `this` (memberCallOn)
                    continue;
                }
                if (pointerCallee(id, s) != nullptr) { pointerCalls.push_back(id.v); continue; }     // its callee walked as any value
                if (const Type *obj = derefFunctor(callee, s)) {
                    if (overScopedCall(id)) { functors.push_back(id.v); continue; }
                    const Type *full = nullptr;
                    const std::string why = memberCallOn(id, s, *calls, obj, "operator()", &chosen, &full);
                    if (!why.empty() && why.back() == ')' && heldUnchosen(id, why.substr(0, why.size() - 1))) continue;     // `(*f)(std::forward<A>(a)...)`
                    if (!why.empty()) return why + "; its callee a function object through `*`";
                    (*calls)[id.v] = chosen;
                    if (full != nullptr) (*members)[id.v] = full;
                    continue;
                }
                const std::unordered_map<std::uint32_t, Parser::Resolved>::const_iterator self = p_.resolutions_.find(id.v);
                const bool viaThis = callee.valid() && p_.syntaxTree_.node(callee).kind == Kind::Member && thisObjectClass(callee, s) != nullptr;
                bool implicit = callee.valid() && (p_.syntaxTree_.node(callee).kind == Kind::Name || viaThis) && self != p_.resolutions_.end() &&
                                self->second.what == Parser::Resolved::Call && self->second.hasThis;
                // A type-dependent argument: `f(t)` by a name the read resolved, ranked under the binding by implicitMemberCall.
                bool dependent = (n.marks & (syntax::TypeDependent | syntax::DependentName)) != 0;
                for (std::uint32_t c = 1; c < n.count; c++)
                    dependent = dependent || (p_.syntaxTree_.node(p_.syntaxTree_.child(id, c)).marks & (syntax::TypeDependent | syntax::DependentName)) != 0;
                if (implicit && dependent && (viaThis || (p_.syntaxTree_.node(callee).marks & (syntax::TypeDependent | syntax::DependentName)) != 0)) implicit = false;
                if (!implicit && callee.valid() && p_.syntaxTree_.node(callee).kind == Kind::Name &&
                    (p_.syntaxTree_.node(callee).marks & syntax::DependentName) != 0 && foundMembers(callee)) {
                    if (overScopedCall(id)) { heldMembers.push_back(id.v); continue; }
                    const Type *full = nullptr;
                    const std::string why = dependentMemberCall(id, s, *calls, &chosen, &full);
                    if (heldUnchosen(id, why)) continue;
                    if (!why.empty()) return why + "; its callee " + calleeShape(id, s);
                    (*calls)[id.v] = (*calls)[callee.v] = chosen;
                    (*members)[id.v] = (*members)[callee.v] = full;
                    continue;
                }
                if (implicit) {
                    const Type *full = nullptr;
                    syntax::NodeId at = id;
                    std::unordered_map<std::uint32_t, syntax::NodeId>::const_iterator u = up.find(at.v);
                    while (u != up.end() && p_.syntaxTree_.node(u->second).kind == Kind::Paren) at = u->second, u = up.find(at.v);
                    const std::string why = implicitMemberCall(id, s, *calls, &chosen, &full, u != up.end() ? u->second : syntax::NodeId());
                    if (!why.empty()) return why + "; its callee " + calleeShape(id, s);
                    (*calls)[id.v] = chosen, (*members)[id.v] = full;
                    if (viaThis || p_.resolutions_.count(callee.v) != 0) (*calls)[callee.v] = chosen, (*members)[callee.v] = full;
                    continue;
                }
                if (callee.valid() && p_.syntaxTree_.node(callee).kind == Kind::Member && boundObjectClass(callee, s) != nullptr) {
                    const Type *full = nullptr;
                    const std::string why = boundMemberCall(id, s, *calls, &chosen, &full);
                    if (!why.empty() && why.back() == ')' && heldUnchosen(id, why.substr(0, why.size() - 1))) continue;     // `tree_.insertUnique(std::move(v))`
                    if (!why.empty()) return why + "; its callee " + calleeShape(id, s);
                    (*calls)[id.v] = (*calls)[callee.v] = chosen;
                    if (full != nullptr) (*members)[id.v] = (*members)[callee.v] = full;     // a static one has no `this` (memberCallOn)
                    continue;
                }
                const std::size_t plainStatic = fixedStaticCall(id);
                if (plainStatic != Parser::PendingBody::npos()) {     // [temp.nondep]: `Live::everything()`, the read's own choice
                    (*calls)[id.v] = (*calls)[callee.v] = plainStatic;
                    continue;
                }
                const Type *fixed = callee.valid() && p_.syntaxTree_.node(callee).kind == Kind::Member ? fixedObjectClass(callee) : nullptr;
                if (fixed != nullptr && overReadLocal(fixed->unqualified()->templateArgs())) fixed = need(s, fixed).type;     // `throws.push_back(t)`, a local class's vector
                if (fixed != nullptr) {     // [temp.nondep]: `live.join(x)`, `live` of a class no binding changes
                    const Type *full = nullptr;
                    const std::string &t = p_.syntaxTree_.text(callee);
                    const std::string why = memberCallOn(id, s, *calls, fixed, t.substr(t.compare(0, 2, "->") == 0 ? 2 : 1), &chosen, &full, true);
                    if (!why.empty() && why.back() == ')' && heldUnchosen(id, why.substr(0, why.size() - 1))) continue;     // `out.push_back(a[i]->f())`: asked once the argument's call is chosen (castsAfter)
                    if (!why.empty()) return why + "; its callee a member of a class no binding changes";
                    (*calls)[id.v] = (*calls)[callee.v] = chosen;
                    if (full != nullptr) (*members)[id.v] = (*members)[callee.v] = full;
                    continue;
                }
                const Type *over = callee.valid() && p_.syntaxTree_.node(callee).kind == Kind::Member && needing_ != nullptr ? overReadObject(callee, s) : nullptr;
                if (over != nullptr) {     // R5 (m8r5e40): `a.size()`, `a` of a class the read named over its parameter
                    const Type *full = nullptr;
                    const std::string why = memberCallOn(id, s, *calls, over, p_.syntaxTree_.text(callee).substr(1), &chosen, &full);
                    if (!why.empty()) return why + "; its callee a member of a class the read named over its parameter";
                    const Type *rt = p_.lookup_.functions_[chosen].returns;
                    syntax::NodeId at = id;
                    std::unordered_map<std::uint32_t, syntax::NodeId>::const_iterator u = up.find(at.v);
                    while (u != up.end() && p_.syntaxTree_.node(u->second).kind == Kind::Paren) at = u->second, u = up.find(at.v);
                    const bool paired = u != up.end() && prvaluePair(u->second, s) != nullptr;     // `a.base() != b.base()`: boundOperator's pair
                    if (!paired && !(rt->isReference() ? rt->referent() : rt)->unqualified()->isScalar() && !rt->isVoid())
                        return "a member call on a class the read named over its parameter, returning a class, whose operators the replay chooses";
                    const std::vector<const Type *> &ps = p_.lookup_.functions_[chosen].params;     // `a.compare(b)`: b's slot as the replay lays it
                    for (std::size_t i = 0; i < ps.size(); i++)
                        if (!ps[i]->isReference() && ps[i]->unqualified()->isStructOrUnion())
                            return "a member call on a class the read named over its parameter, taking a class by value, whose argument's slot the replay lays";
                    (*calls)[id.v] = (*calls)[callee.v] = chosen;
                    if (full != nullptr) (*members)[id.v] = (*members)[callee.v] = full;
                    continue;
                }
                const Type *held = callee.valid() ? heldMemberObject(callee, s) : nullptr;
                if (held != nullptr) {     // `edges.push_back(e)`: a data member through implicit this, of a class under the binding
                    const Type *full = nullptr;
                    const std::string &t = p_.syntaxTree_.text(callee);
                    const std::string why = memberCallOn(id, s, *calls, held, t.substr(t.compare(0, 2, "->") == 0 ? 2 : 1), &chosen, &full);
                    if (!why.empty()) return why + "; its callee a member of a data member through implicit this";
                    const Type *rt = p_.lookup_.functions_[chosen].returns;
                    if (!(rt->isReference() ? rt->referent() : rt)->unqualified()->isScalar() && !rt->isVoid())
                        return "a member call on a data member through implicit this, returning a class, whose operators the replay chooses";
                    const std::vector<const Type *> &ps = p_.lookup_.functions_[chosen].params;
                    for (std::size_t i = 0; i < ps.size(); i++)
                        if (!ps[i]->isReference() && ps[i]->unqualified()->isStructOrUnion())
                            return "a member call on a data member through implicit this, taking a class by value, whose argument's slot the replay lays";
                    (*calls)[id.v] = (*calls)[callee.v] = chosen;
                    if (full != nullptr) (*members)[id.v] = (*members)[callee.v] = full;
                    continue;
                }
                const syntax::NodeId on = callee.valid() && p_.syntaxTree_.node(callee).kind == Kind::Member && p_.syntaxTree_.node(callee).count == 1 &&
                                          p_.syntaxTree_.text(callee).compare(0, 1, ".") == 0 ? p_.syntaxTree_.child(callee, 0) : syntax::NodeId();
                const Type *ofMember = on.valid() ? memberOperand(on, s) : nullptr;
                if (ofMember != nullptr) {     // `f.blocks.size()`: a bound class's class member, its member function's this
                    const Type *full = nullptr;
                    const std::string why = memberCallOn(id, s, *calls, ofMember, p_.syntaxTree_.text(callee).substr(1), &chosen, &full);
                    if (!why.empty()) return why + "; its callee a member of a bound class's data member";
                    const Type *rt = p_.lookup_.functions_[chosen].returns;
                    if (!(rt->isReference() ? rt->referent() : rt)->unqualified()->isScalar() && !rt->isVoid())
                        return "a member call on a bound class's data member, returning a class, whose operators the replay chooses";
                    const std::vector<const Type *> &ps = p_.lookup_.functions_[chosen].params;
                    for (std::size_t i = 0; i < ps.size(); i++)
                        if (!ps[i]->isReference() && ps[i]->unqualified()->isStructOrUnion())
                            return "a member call on a bound class's data member, taking a class by value, whose argument's slot the replay lays";
                    (*calls)[id.v] = (*calls)[callee.v] = chosen;
                    if (full != nullptr) (*members)[id.v] = (*members)[callee.v] = full;
                    continue;
                }
                const Type *unconst = constThisCast(callee) ? castObjectClass(callee, s) : nullptr;
                if (unconst != nullptr) {     // R5 (m8r5e78): `const_cast<C *>(this)->find(k)`, the bound class's own set, non-const
                    const Type *full = nullptr;
                    const std::string &t = p_.syntaxTree_.text(callee);
                    const std::string why = memberCallOn(id, s, *calls, unconst, t.substr(t.compare(0, 2, "->") == 0 ? 2 : 1), &chosen, &full);
                    if (!why.empty()) return why + "; its callee its own class's member through `const_cast<C *>(this)`";
                    const Type *got = p_.lookup_.functions_[chosen].returns->unqualified();     // __hash_table:84: iterator -> const_iterator
                    if (up.count(id.v) != 0 && p_.syntaxTree_.node(up.at(id.v)).kind == Kind::Return && got->isStructOrUnion() &&
                        (bodyReturns_ == nullptr || bodyReturns_->unqualified() != got)) {     // m8r5e82: [stmt.return]/2, [class.conv.ctor]
                        const Type *rc = bodyReturns_ == nullptr ? nullptr : bodyReturns_->unqualified();
                        const std::vector<const Type *> one(1, got);
                        if (rc != nullptr && rc->isStructOrUnion() && returnsConverted_ != nullptr) instantiateConstructorTemplates(rc, one, p_.syntaxTree_.node(id).loc);
                        const std::vector<std::size_t> *set = rc == nullptr || !rc->isStructOrUnion() ? nullptr : p_.lookup_.overloadsOf(Parser::constructorKey(rc->tag()));
                        std::size_t best = 0;
                        const std::string what = "a call through `const_cast<C *>(this)` whose class result the return converts to another class";
                        const std::string ranked = set == nullptr || returnsConverted_ == nullptr ? what + ", which the lowering does not build" : rankedBest(*set, one, what, &best);
                        if (!ranked.empty()) return ranked;
                        const Signature &f = p_.lookup_.functions_[best];
                        if (f.isExplicit || f.access != Access::Public || f.deleted || f.params.size() != 1 || !f.params[0]->isReference() ||
                            !f.params[0]->referent()->isConst() || f.params[0]->referent()->unqualified() != got)
                            return what + ", by a constructor other than a public `C(const D &)`";
                        (*returnsConverted_)[id.v] = std::make_pair(best, temporarySignature(best));
                    }
                    (*calls)[id.v] = (*calls)[callee.v] = chosen;
                    if (full != nullptr) (*members)[id.v] = (*members)[callee.v] = full;
                    continue;
                }
                syntax::NodeId of = callee.valid() && p_.syntaxTree_.node(callee).kind == Kind::Member && p_.syntaxTree_.node(callee).count == 1
                                    ? p_.syntaxTree_.child(callee, 0) : syntax::NodeId();
                while (of.valid() && p_.syntaxTree_.node(of).kind == Kind::Paren && p_.syntaxTree_.node(of).count == 1) of = p_.syntaxTree_.child(of, 0);
                if (of.valid() && p_.syntaxTree_.node(of).kind == Kind::Member && p_.syntaxTree_.text(of).compare(0, 1, ".") == 0 && resultOf(of).valid()) {
                    memberResults.push_back(id.v), resultCallees.insert(callee.v);     // `s[k].dir.ends()`: once s[k] is chosen
                    continue;
                }
                if (callee.valid() && p_.syntaxTree_.node(callee).kind == Kind::Member && resultOf(callee).valid()) {
                    results.push_back(id.v), resultCallees.insert(callee.v);
                    continue;
                }
                std::string why;
                if (memberTypeTemporary(id, s, *calls, &chosen, &why)) {
                    // `iterator(f(x))`: f is chosen after the walk (requestAll), so the temporary is asked again then (castsAfter).
                    if (castsHeld_ != nullptr && why == std::string("a class temporary of a member type: ") + NotChosen) {
                        castsHeld_->push_back(id.v);
                        continue;
                    }
                    if (!why.empty()) return why + "; its callee " + calleeShape(id, s);
                    if (chosen != static_cast<std::size_t>(-1)) (*calls)[id.v] = (*calls)[p_.syntaxTree_.child(id, 0).v] = chosen;
                    continue;
                }
                why = dependentCall(id, s, *calls, &chosen);
                if (why == DeducedCall) { requests->push_back(id); continue; }
                if (heldUnchosen(id, why)) continue;
                if (!why.empty()) return why + "; its callee " + calleeShape(id, s);
                (*calls)[id.v] = (*calls)[p_.syntaxTree_.child(id, 0).v] = chosen;
                continue;
            }
            case Kind::Cast: {
                // A static_cast to a reference names its operand (Parser::staticCast): a name of the referent's type, as std::forward's.
                const std::unordered_map<std::uint32_t, std::pair<const Type *, bool> >::const_iterator c = p_.refCastTypes_.find(id.v);
                const syntax::NodeId o = n.count == 1 ? p_.syntaxTree_.child(id, 0) : syntax::NodeId();
                const std::unordered_map<std::uint32_t, Parser::Resolved>::const_iterator r = o.valid() ? p_.resolutions_.find(o.v) : p_.resolutions_.end();
                std::size_t built = 0;
                std::string classWhy;
                if (c == p_.refCastTypes_.end() && n.count == 0 && p_.castTypes_.count(id.v) != 0 && valueInitClass(id, s, &built, &classWhy)) {
                    if (!classWhy.empty()) return classWhy + castShape(id, s);
                    const Kind at = up.count(id.v) != 0 ? p_.syntaxTree_.node(up.at(id.v)).kind : Kind::Block;     // the replay's elided temporaries
                    // R5 (m8r5e79): or a call's argument, `value_type(k, V())`, its temporary the lowering's own (map:97)
                    const bool argument = at == Kind::Call && p_.syntaxTree_.child(up.at(id.v), 0).v != id.v;
                    if (at != Kind::Return && at != Kind::Var && !argument)     // m8r5e62: split by where it stands
                        return "a value-initialised class `T()` but a return's or a declarator's, whose temporary the replay lays a slot for, under " +
                               std::string(syntax::kindName(at)) + castShape(id, s);
                    if (built != static_cast<std::size_t>(-1)) (*calls)[id.v] = built;     // Typer::boundCall's Temporary
                    continue;
                }
                if (castsHeld_ != nullptr && classCastTarget(id, s) != nullptr) {     // its operand's call chosen first: castsAfter
                    castsHeld_->push_back(id.v);
                    continue;
                }
                if (c == p_.refCastTypes_.end() && p_.castTypes_.count(id.v) != 0) {
                    const std::string why = valueCast(id, s);
                    if (!why.empty()) return why + castShape(id, s);
                    continue;
                }
                if (p_.syntaxTree_.text(id).compare(0, 12, "static_cast<") != 0 || c == p_.refCastTypes_.end())
                    return "a cast other than a static_cast to a reference, which the read records no type for" + castShape(id, s);
                if (p_.dependentType(castUnder(s, c->second).first))
                    return "a static_cast to a member type of a class the binding has not made" + castShape(id, s);
                if (p_.syntaxTree_.node(o).kind != Kind::Name || r == p_.resolutions_.end() || r->second.type == nullptr ||
                    valueUnder(s, r->second.type)->unqualified() != castUnder(s, c->second).first->unqualified())
                    return "a static_cast to a reference over another type, which the replay converts" + castShape(id, s);
                continue;
            }
            case Kind::MemInit: {     // R5-m: a scalar member's `: m(v)` or `: m()`, stored by the lowering's memberInits as the replay's
                const Member *m = initClass != nullptr && initClass->isStructOrUnion() ? initClass->findMember(p_.syntaxTree_.text(id)) : nullptr;
                const Type *u = m != nullptr ? m->type->unqualified() : nullptr;
                // and a class member's `: m(args)`, its constructor chosen as the replay's (membersBuilt); `: m()` too by a default
                // taking no defaults, an implicit one's member zeroed first ([dcl.init]/8, recorded as the replay's `zeroed`)
                const Signature *dc = u != nullptr && n.count == 0 ? p_.classes_.defaultConstructorOf(u) : nullptr;
                const bool built = u != nullptr && (n.count >= 1 || (dc != nullptr && (dc->params.empty() || defaultedDefault(u) != nullptr))) && !u->isArray() &&
                                   p_.constructedClass(*m) != nullptr;
                // or a class with no constructor copied from a local of its own type, which memberInits copies as its bytes, or moved
                // from one by a static_cast to its rvalue reference (pair's `second(static_cast<T2 &&>(b))`)
                const syntax::NodeId a = n.count == 1 ? p_.syntaxTree_.child(id, 0) : syntax::NodeId();
                const std::unordered_map<std::uint32_t, Parser::Resolved>::const_iterator r = a.valid() ? p_.resolutions_.find(a.v) : p_.resolutions_.end();
                const std::unordered_map<std::uint32_t, std::pair<const Type *, bool> >::const_iterator moveCast =
                    a.valid() && p_.syntaxTree_.node(a).kind == Kind::Cast && p_.syntaxTree_.node(a).count == 1 ? p_.refCastTypes_.find(a.v) : p_.refCastTypes_.end();
                const bool movedCall = a.valid() && p_.syntaxTree_.node(a).kind == Kind::Call && p_.syntaxTree_.node(a).count == 2 &&
                                       p_.syntaxTree_.text(p_.syntaxTree_.child(a, 0)) == "std::move";     // `f(std::move(g))`
                const bool moved = movedCall || (moveCast != p_.refCastTypes_.end() && castUnder(s, moveCast->second).first->unqualified() == u);
                syntax::NodeId copiedFrom = a;
                if (moved) copiedFrom = p_.syntaxTree_.child(a, movedCall ? 1 : 0);
                std::unordered_map<std::uint32_t, Parser::Resolved>::const_iterator rc = r;
                if (moved) rc = p_.resolutions_.find(copiedFrom.v);
                const bool copied = u != nullptr && u->isStructOrUnion() && !m->type->isReference() && !built && rc != p_.resolutions_.end() &&
                                    p_.syntaxTree_.node(copiedFrom).kind == Kind::Name && rc->second.what == Parser::Resolved::Local &&
                                    rc->second.type != nullptr && boundTo(need(s, rc->second.type).type) == u;
                // or such a class copied from a member of a local or parameter, `: h_(o.h_)` (__hash_table's copy), as memberInits copies it
                bool fromMember = false;
                // or by its copy constructor (pair's `first(p.first)`), which binds that member by reference
                if (u != nullptr && u->isStructOrUnion() && !m->type->isReference() && a.valid() && p_.syntaxTree_.node(a).kind == Kind::Member &&
                    p_.syntaxTree_.node(a).count == 1) {
                    const std::string &spelt = p_.syntaxTree_.text(a);
                    const bool arrow = spelt.compare(0, 2, "->") == 0;
                    const syntax::NodeId o = p_.syntaxTree_.child(a, 0);
                    const std::unordered_map<std::uint32_t, Parser::Resolved>::const_iterator ro = p_.resolutions_.find(o.v);
                    const Type *ot = p_.syntaxTree_.node(o).kind == Kind::Name && ro != p_.resolutions_.end() && ro->second.what == Parser::Resolved::Local &&
                                     ro->second.type != nullptr ? need(s, ro->second.type).type : nullptr;
                    if (ot != nullptr && ot->isReference()) ot = ot->referent();
                    if (ot != nullptr && arrow) ot = ot->isPointer() ? ot->pointee() : nullptr;
                    const Member *om = ot != nullptr && !p_.dependentType(ot) && ot->unqualified()->isStructOrUnion() && ot->isComplete()
                                       ? ot->unqualified()->findMember(spelt.substr(arrow ? 2 : 1)) : nullptr;
                    fromMember = om != nullptr && om->type != nullptr && !om->type->isReference() && om->type->unqualified() == u &&
                                 (built || p_.constructedClass(*m) == nullptr);
                    if (fromMember) assigned.push_back(a.v);     // reached, its bytes copied by the meminit or bound by its copy
                }
                // or a reference member bound to a local or parameter of its referent's type, its address stored (memberInits)
                const Type *lt = r != p_.resolutions_.end() && r->second.type != nullptr ? need(s, r->second.type).type : nullptr;
                if (lt != nullptr && lt->isReference()) lt = lt->referent();
                const bool bound = u != nullptr && m->type->isReference() && lt != nullptr && !p_.dependentType(lt) &&
                                   p_.syntaxTree_.node(a).kind == Kind::Name && r->second.what == Parser::Resolved::Local &&
                                   lt->unqualified() == m->type->referent()->unqualified() && (!lt->isConst() || m->type->referent()->isConst());
                // R5 (m8r5k31): a base's `: B<T>(args)`, its constructor chosen as the replay's (basesBuilt)
                const bool baseEntry = m == nullptr && initClass != nullptr && !initClass->hasVirtualBase() && n.count >= 1 &&
                                       std::string(memInitShape(id, initClass)) == "a base by its constructor";
                // or a class no constructor builds, `: m()` its bytes zeroed as the lowering's memberInits zeroes them
                const bool zeroedClass = u != nullptr && n.count == 0 && u->isStructOrUnion() && p_.constructedClass(*m) == nullptr;
                const bool scalar = built || copied || fromMember || bound || baseEntry || zeroedClass ||
                                    (u != nullptr && (u->isArithmetic() || u->isPointer() || u->isMemberPointer()) && n.count <= 1);
                bool own = false;     // a member's own initialiser, which the replay makes this constructor's entry (memberDefaults_)
                for (std::size_t q = 0; scalar && q < initClass->members().size(); q++)
                    own = own || p_.memberInit_.count(initClass->tag() + "::" + initClass->members()[q].name) != 0;
                if (baseEntry && !own) continue;
                if (scalar && !own && m->declaredIn == nullptr && m->anonUnion == nullptr && m->inVirtualBase == nullptr) continue;
                return std::string("a 'meminit' in the body; ") + memInitShape(id, initClass) + (own ? ", beside a member's own initialiser" : "");
            }
            case Kind::StringLit: continue;     // the read's array of char, which no binding changes
            case Kind::Typedef: continue;     // `typedef typename D::rep rep;`: its uses carry the read's type, the lowering lays nothing
            case Kind::Throw:     // `throw E(a)` of a class no binding changes: the read's copy into the exception object (Typer::memberBuilt)
                if (n.count == 1 && (p_.syntaxTree_.node(p_.syntaxTree_.child(id, 0)).marks & (syntax::TypeDependent | syntax::DependentName)) == 0) {
                    const std::size_t copy = thrownCopy(id);
                    if (copy == Parser::PendingBody::npos()) return std::string("a 'throw' in the body; its copy not one the read recorded");
                    if (copy != Parser::PendingBody::npos() - 1) p_.noteUsed(copy);     // the exception object's copy, which the replay's read marks
                    const std::string info = thrownInfo(id);
                    if (!info.empty()) return std::string("a 'throw' in the body; ") + info;
                    continue;
                }
                return std::string("a 'throw' in the body");
            case Kind::WordLit:     // R5-l: `true`, `false`, `nullptr` - the Typer's types, the lowering's constants (Lowering::literal)
                if (p_.syntaxTree_.text(id) == "true" || p_.syntaxTree_.text(id) == "false" || p_.syntaxTree_.text(id) == "nullptr") continue;
                return std::string("a 'literal' in the body") + literalShape(id);
            case Kind::Sizeof: {     // R5-l: folded by the read, or at its recorded type's size under the binding (Typer::record)
                const std::string &t = p_.syntaxTree_.text(id);
                bool evaluated = false;     // a call, `new` or lambda in the operand: what the replay's unevaluated read makes, unasked
                for (std::vector<syntax::NodeId> in(1, id); !in.empty() && n.count != 0; ) {
                    const syntax::NodeId o = in.back();
                    in.pop_back();
                    const syntax::Kind k = p_.syntaxTree_.node(o).kind;
                    evaluated = evaluated || k == Kind::Call || k == Kind::New || k == Kind::Lambda || k == Kind::Other;
                    for (std::uint32_t c = 0; c < p_.syntaxTree_.node(o).count; c++) in.push_back(p_.syntaxTree_.child(o, c));
                }
                if (p_.packSized_.count(id.v) != 0 && p_.keywordValues_.count(id.v) != 0) continue;     // `sizeof...(Args)`, counted by its length's read
                if (t.compare(0, 6, "sizeof") != 0 || t.compare(0, 9, "sizeof...") == 0 || evaluated)
                    return std::string("a 'sizeof' in the body") + literalShape(id) + (evaluated ? ", over a call, `new` or lambda" : "");
                if (p_.sizeofTypes_.count(id.v) == 0 && p_.keywordValues_.count(id.v) != 0) continue;
                if (sizedUnder(s, id) == nullptr)
                    return std::string("a 'sizeof' in the body") + literalShape(id) + ", its type not complete under the binding";
                continue;
            }
            case Kind::New: case Kind::Delete: {
                if (boundNew(id, s, deletes) || boundPlaced(id, s, *calls, deletes) || boundDelete(id, s, deletes) ||
                    heldDelete(id, s, deletes) || boundClassNew(id, s, *calls, deletes)) continue;
                const std::unordered_map<std::uint32_t, Parser::NewFacts>::const_iterator nf = p_.newFacts_.find(id.v);
                // [temp.nondep]: `delete b` of a class no binding changes, freed by the facts the read recorded whole (Typer::record)
                if (n.kind == Kind::Delete && nf != p_.newFacts_.end() && nf->second.made != nullptr && nf->second.why.empty() && !nf->second.array &&
                    !overRead(nf->second.made) && nf->second.made->unqualified()->isStructOrUnion() && nf->second.made->unqualified()->isComplete())
                    continue;
                bool held = n.kind == Kind::New && (n.count == 2 || n.count == 1) && p_.syntaxTree_.node(p_.syntaxTree_.child(id, n.count - 1)).kind == Kind::Call;
                for (std::uint32_t c = 0; n.kind == Kind::New && nf != p_.newFacts_.end() && nf->second.userArgs == 0 && c < n.count; c++)
                    held = held || p_.syntaxTree_.node(p_.syntaxTree_.child(id, c)).kind == Kind::Call ||     // `new T(f(a), b)`
                           (n.count == 1 && classCastTarget(p_.syntaxTree_.child(id, c), s) != nullptr);     // `new T(C(f(a)))`
                for (std::uint32_t c = 1; n.kind == Kind::New && nf != p_.newFacts_.end() && (nf->second.userArgs == 1 || nf->second.placed) && c < n.count; c++)
                    held = held || p_.syntaxTree_.node(p_.syntaxTree_.child(id, c)).kind == Kind::Call;     // `new (p) T(f(a), g(b))`
                if (held) {
                    (*deletes)[id.v] = Deleted();     // `new (p) T(f(v))`, `new T(f(v))`: asked again once the requests chose f (placedAfter)
                    continue;
                }
                return std::string("a '") + syntax::kindName(n.kind) + "' in the body; " + newShape(id, s);
            }
            case Kind::Switch: case Kind::Case: case Kind::Default: {     // R5: a switch over no parameter, its labels the read's values
                bool dependent = false;
                for (std::vector<syntax::NodeId> under(n.count != 0 && n.kind != Kind::Default ? 1 : 0, p_.syntaxTree_.child(id, 0)); !under.empty(); ) {
                    const syntax::NodeId u = under.back();
                    under.pop_back();
                    const syntax::Node un = p_.syntaxTree_.node(u);
                    const std::unordered_map<std::uint32_t, Parser::Resolved>::const_iterator r = p_.resolutions_.find(u.v);
                    const bool known = un.kind == Kind::IntLit || un.kind == Kind::CharLit || un.kind == Kind::WordLit || un.kind == Kind::Paren ||
                                       un.kind == Kind::Unary || un.kind == Kind::Binary || un.kind == Kind::Conditional ||
                                       (un.kind == Kind::Name && r != p_.resolutions_.end() && r->second.what == Parser::Resolved::Enumerator) ||
                                       (un.kind == Kind::Sizeof && p_.sizeofTypes_.count(u.v) == 0 && p_.keywordValues_.count(u.v) != 0);
                    dependent = dependent || (un.marks & (syntax::TypeDependent | syntax::ValueDependent | syntax::DependentName)) != 0 ||
                                (n.kind == Kind::Case && !known);
                    for (std::uint32_t c = 0; n.kind == Kind::Case && c < un.count; c++) under.push_back(p_.syntaxTree_.child(u, c));
                }
                if (!dependent && (n.kind != Kind::Case || p_.caseFacts_.count(id.v) != 0)) continue;
                return std::string("a '") + syntax::kindName(n.kind) + "' in the body" + (dependent ? ", its value over a parameter or a form left to the replay" : "");
            }
            case Kind::Lambda: {     // its closure made for the instance (localClassesMade), built from the read's facts under the binding
                const std::unordered_map<std::uint32_t, Parser::LambdaFacts>::const_iterator f = p_.lambdaFacts_.find(id.v);
                if (f != p_.lambdaFacts_.end() && f->second.type != nullptr && readLocalMade(s, f->second.type)) continue;
                return "a 'lambda' in the body";
            }
            default:
                return std::string("a '") + syntax::kindName(n.kind) + "' in the body" + literalShape(id);
            }
        }
        bool asked = false;
        for (std::size_t q = 0; q < requests->size(); q++)     // a requested call, or its callee (`std::move`), which requestAll records
            asked = asked || (*requests)[q].v == id.v || (p_.syntaxTree_.node((*requests)[q]).kind == Kind::Call &&
                                                          p_.syntaxTree_.child((*requests)[q], 0).v == id.v);
        for (std::size_t q = 0; q < scoped.size(); q++) asked = asked || scoped[q] == id.v || p_.syntaxTree_.child(syntax::NodeId(scoped[q]), 0).v == id.v;
        for (std::size_t q = 0; q < functors.size(); q++) asked = asked || functors[q] == id.v;
        for (std::size_t q = 0; castsHeld_ != nullptr && q < castsHeld_->size(); q++)     // a temporary asked again once its arguments are chosen
            asked = asked || (*castsHeld_)[q] == id.v || p_.syntaxTree_.child(syntax::NodeId((*castsHeld_)[q]), 0).v == id.v;
        asked = asked || std::find(pointerCalls.begin(), pointerCalls.end(), id.v) != pointerCalls.end();
        asked = asked || resultCallees.count(id.v) != 0 || std::find(results.begin(), results.end(), id.v) != results.end() ||
                std::find(resultMembers.begin(), resultMembers.end(), id.v) != resultMembers.end() ||
                std::find(memberResults.begin(), memberResults.end(), id.v) != memberResults.end();
        asked = asked || (plainsHeld_ != nullptr && plainsHeld_->count(id.v) != 0);     // a plain class's temporary and its callee
        if (calls->count(id.v) != 0 || asked) continue;      // the read's record of a dependent-name call is no record: dependentCall's or requestCall's is
        const std::unordered_map<std::uint32_t, Parser::Resolved>::const_iterator r = p_.resolutions_.find(id.v);
        const auto scope = n.kind == Kind::Name && r == p_.resolutions_.end() ? p_.scopedStatics_.find(id.v) : p_.scopedStatics_.end();
        std::size_t named = Parser::PendingBody::npos();
        if (scope != p_.scopedStatics_.end()) {     // `&C<T>::f`: a static member function named as a value, its address under the binding
            const std::string why = scopedAddress(scope->second, s, &named);
            if (!why.empty()) return why;
        }
        const Type *in = scope != p_.scopedStatics_.end() && scope->second.first != nullptr ? need(s, scope->second.first).type : nullptr;
        const EnumConst *e = in != nullptr && enumeratorsHeld_ != nullptr && !p_.dependentType(in) && in->unqualified()->isStructOrUnion()
                             ? p_.lookup_.enumInClass(in->unqualified(), scope->second.second) : nullptr;
        if (named == Parser::PendingBody::npos() && e != nullptr && !e->valueDependent) {     // `T::e`, as enumeratorValue makes it
            (*enumeratorsHeld_)[id.v] = std::make_pair(e->value, e->type != nullptr ? e->type : p_.types_.intType());
            continue;
        }
        const Type::StaticMember *sm = in != nullptr && enumeratorsHeld_ != nullptr && !p_.dependentType(in) && in->unqualified()->isStructOrUnion()
                                       ? in->unqualified()->findStaticMember(scope->second.second) : nullptr;
        if (named == Parser::PendingBody::npos() && sm != nullptr && sm->folded && sm->type != nullptr && sm->type->isInteger()) {     // `R::num`: its class's folded constant
            (*enumeratorsHeld_)[id.v] = std::make_pair(sm->value, sm->type->unqualified());
            continue;
        }
        if (named != Parser::PendingBody::npos()) {
            (*addresses)[id.v] = named;
            const std::unordered_map<std::uint32_t, syntax::NodeId>::const_iterator u = up.find(id.v);
            if (u != up.end() && p_.syntaxTree_.node(u->second).kind == Kind::Unary && p_.syntaxTree_.text(u->second) == "&")
                (*addresses)[u->second.v] = named;
            continue;
        }
        // A member door's, or a free template's dependent one (`T::s;`, `2 * X::value` beside a by-value parameter of a class).
        if ((madeClass != nullptr || (n.marks & (syntax::DependentName | syntax::TypeDependent)) != 0) && n.kind == Kind::Name &&
            r == p_.resolutions_.end() && p_.syntaxTree_.text(id).find("::") != std::string::npos)
            return "a qualified name the read did not resolve (`X::value`), which the Typer leaves untyped";
        // R5-g: a member door's `?:`, or one the read held for a dependent arm, from its two arms typed under the binding.
        if (n.kind == Kind::Conditional && (madeClass != nullptr || (r != p_.resolutions_.end() && r->second.type != nullptr &&
                                                                      p_.dependentType(need(s, r->second.type).type)))) {
            std::string shape;
            const std::string why = conditionalShape(id, s, *calls, *members, &shape);
            if (!why.empty()) return why;
            conditionals.push_back(shape);
            continue;
        }
        if (r != p_.resolutions_.end() && r->second.type != nullptr && p_.dependentType(need(s, r->second.type).type)) {
            if (n.kind == Kind::Name && autoLocalType(id, s, false) != nullptr) continue;     // m8r5k47: the Typer's autoType types it
            return std::string("a '") + syntax::kindName(n.kind) + "' the read resolved to a type the binding does not carry";
        }
        if (n.kind == Kind::Unary && p_.syntaxTree_.text(id) == "+" && n.count == 1 &&
            (p_.syntaxTree_.node(p_.syntaxTree_.child(id, 0)).marks & syntax::TypeDependent) != 0)
            return "a unary '+' over a dependent name, which the replay records as its operand";     // unaryNode hands `v` on
        const std::unordered_map<std::uint32_t, const Type *>::const_iterator v = p_.declaredTypes_.find(id.v);
        const Type *declared = v != p_.declaredTypes_.end() ? need(s, v->second).type : nullptr;
        if (n.kind == Kind::Var && declared != nullptr && ((p_.dependentType(declared) && autoVarType(id, s, false) == nullptr) ||     // a member pointer `substituted` keeps as written
            (declared->unqualified()->isMemberPointer() && p_.dependentType(declared->unqualified()->pointee()))))
            return "a 'var' declared with a type the binding does not carry";
        // The read's own local enumeration (`$read$f::E`) is no instance's: the replay declares its own ([basic.scope.block]).
        if (n.kind == Kind::Var && declared != nullptr && declared->unqualified()->isEnumeration() && Parser::underRead(declared->unqualified()->tag()))
            return "a 'var' of the read's own local enumeration, which the replay declares anew";
    }
    std::sort(scoped.begin(), scoped.end());     // an argument's call before the call it is passed to, as requestAll orders
    for (std::size_t q = 0; q < scoped.size(); q++) {
        std::size_t chosen = 0;
        const std::string why = scopedCall(syntax::NodeId(scoped[q]), s, *calls, &chosen);
        if (!why.empty()) return why + "; its callee " + calleeShape(syntax::NodeId(scoped[q]), s);
        (*calls)[scoped[q]] = (*calls)[p_.syntaxTree_.child(syntax::NodeId(scoped[q]), 0).v] = chosen;
    }
    std::sort(functors.begin(), functors.end());
    for (std::size_t q = 0; q < functors.size(); q++) {
        std::size_t chosen = 0;
        const Type *full = nullptr;
        const Type *obj = derefFunctor(p_.syntaxTree_.child(syntax::NodeId(functors[q]), 0), s);
        const std::string why = obj != nullptr ? memberCallOn(syntax::NodeId(functors[q]), s, *calls, obj, "operator()", &chosen, &full)
                                               : functorCall(syntax::NodeId(functors[q]), s, *calls, &chosen, &full);
        if (!why.empty()) return why + "; its callee " + calleeShape(syntax::NodeId(functors[q]), s);
        (*calls)[functors[q]] = chosen, (*members)[functors[q]] = full;
    }
    std::sort(heldMembers.begin(), heldMembers.end());
    for (std::size_t q = 0; q < heldMembers.size(); q++) {
        std::size_t chosen = 0;
        const Type *full = nullptr;
        const syntax::NodeId call(heldMembers[q]), callee = p_.syntaxTree_.child(call, 0);
        const std::string why = dependentMemberCall(call, s, *calls, &chosen, &full);
        if (!why.empty()) return why + "; its callee " + calleeShape(call, s);
        (*calls)[call.v] = (*calls)[callee.v] = chosen;
        (*members)[call.v] = (*members)[callee.v] = full;
    }
    std::sort(results.begin(), results.end());     // `f().g().h()`: the inner call on a result before the outer
    for (std::size_t q = 0; q < results.size(); q++) {
        const syntax::NodeId call(results[q]), callee = p_.syntaxTree_.child(call, 0);
        // `function(std::move(f)).swap(*this)`, `duration_cast<D>(d).count()`: a result held or requested, and so the call on it
        const std::uint32_t r = resultOf(callee).v;
        bool held = castsHeld_ != nullptr && std::find(castsHeld_->begin(), castsHeld_->end(), r) != castsHeld_->end();
        for (std::size_t k = 0; castsHeld_ != nullptr && k < requests->size(); k++) held = held || (*requests)[k].v == r;
        if (held) { castsHeld_->push_back(call.v); continue; }
        const std::string why = resultMemberCall(call, resultOf(callee), s, calls, members);
        if (!why.empty()) return why;
    }
    for (std::size_t q = 0; q < elementOperators.size(); q++) {
        const syntax::NodeId id(elementOperators[q]);
        for (std::uint32_t c = 0; c < 2; c++) {
            operandTypes_.erase(p_.syntaxTree_.child(id, c).v);
            const Type *e = classElement(p_.syntaxTree_.child(id, c), s, *calls);
            if (e != nullptr) operandTypes_[p_.syntaxTree_.child(id, c).v] = e;
        }
        std::string why = boundOperator(id, s, classBound, calls, members);
        if (why == DeducedCall) requests->push_back(id), why.clear();
        if (!why.empty()) return "an operator over a class element of a class the read named over its parameter; " + why;
    }
    for (std::size_t q = 0; q < resultAssigns.size(); q++) {
        const syntax::NodeId id(resultAssigns[q]), v = p_.syntaxTree_.child(id, 1);
        syntax::NodeId at = v;
        while (p_.syntaxTree_.node(at).kind == Kind::Paren && p_.syntaxTree_.node(at).count == 1) at = p_.syntaxTree_.child(at, 0);
        bool temporary = false, unnamed = false;
        const Type *cls = resultClass(at, resultOf(at), s, *calls, *members, &temporary);
        const Member *m = cls != nullptr && !temporary ? cls->unqualified()->findMember(p_.syntaxTree_.text(at).substr(1)) : nullptr;
        if (m != nullptr && m->type->isScalar()) continue;
        const Type *to = boundObjectType(p_.syntaxTree_.child(id, 0), s, classBound, &unnamed);
        if (to == nullptr) to = fixedLvalueClass(p_.syntaxTree_.child(id, 0));
        if (m == nullptr || m->type->isReference() || to == nullptr || to->unqualified() != m->type->unqualified() || to->isConst() || !to->unqualified()->isComplete())
            return "an assignment from a class data member of a call's result to other than an lvalue of its class";
        const std::string why = assignOperator(to->unqualified(), false, v, assigns);
        if (!why.empty()) return why;
    }
    for (std::size_t q = 0; q < memberOperators.size(); q++) {
        const syntax::NodeId id(memberOperators[q]);
        bool typed = false;
        for (std::uint32_t c = 0; c < 2; c++) {
            operandTypes_.erase(p_.syntaxTree_.child(id, c).v);
            syntax::NodeId at = p_.syntaxTree_.child(id, c);
            while (p_.syntaxTree_.node(at).kind == Kind::Paren && p_.syntaxTree_.node(at).count == 1) at = p_.syntaxTree_.child(at, 0);
            if (!resultMember(at)) continue;
            bool temporary = false;
            const Type *cls = resultClass(at, resultOf(at), s, *calls, *members, &temporary);
            const Member *m = cls != nullptr && !temporary ? cls->unqualified()->findMember(p_.syntaxTree_.text(at).substr(1)) : nullptr;
            if (m != nullptr && m->type->isScalar()) continue;
            if (m == nullptr || m->type->isReference() || !m->type->unqualified()->isStructOrUnion())
                return "an operator over a data member of a call's result the binding gives no class lvalue of";
            operandTypes_[p_.syntaxTree_.child(id, c).v] = cls->isConst() && !m->isMutable ? p_.types_.withConst(m->type) : m->type;
            typed = true;
        }
        for (std::uint32_t c = 0; !typed && c < 2; c++)
            if (boundObject(p_.syntaxTree_.child(id, c), s, classBound) || memberOperand(p_.syntaxTree_.child(id, c), s) != nullptr)
                return "an operator over a scalar data member of a call's result and a class's object";
        if (!typed) continue;
        std::string why = boundOperator(id, s, classBound, calls, members);
        if (why == DeducedCall) requests->push_back(id), why.clear();
        if (!why.empty()) return "an operator over a class data member of a call's result; " + why;
    }
    for (std::size_t q = 0; q < resultMembers.size(); q++) {     // a scalar data member of f()'s class, which the Typer types (boundMember)
        const syntax::NodeId id(resultMembers[q]);
        bool temporary = false;
        const Type *c = resultClass(id, resultOf(id), s, *calls, *members, &temporary);
        const std::string &t = p_.syntaxTree_.text(id);
        const std::string name = t.substr(t.compare(0, 2, "->") == 0 ? 2 : 1);
        if (c == nullptr && t.compare(0, 2, "->") == 0 && (c = resultClass(id, resultOf(id), s, *calls, *members, &temporary, false)) != nullptr)
            c = temporary ? arrowAnswer(c, p_.syntaxTree_.child(id, 0)) : nullptr, temporary = false;
        if (c == nullptr && t.compare(0, 2, ".~") == 0) {     // deque<int>'s `back().~T()`: a scalar lvalue's pseudo-destructor, nothing done
            const std::map<std::uint32_t, const Type *>::const_iterator fm = members->find(resultOf(id).v);
            const std::map<std::uint32_t, std::size_t>::const_iterator fc = calls->find(resultOf(id).v);
            const Type *rt = fm != members->end() && fm->second != nullptr && fm->second->isFunction() ? fm->second->returns()
                           : fc != calls->end() ? p_.lookup_.functions_[fc->second].returns : nullptr;
            if (rt != nullptr && rt->isReference() && !rt->isRValueReference() && rt->referent()->isScalar() && !p_.dependentType(rt)) continue;
        }
        if (c != nullptr && !temporary && t.compare(0, 2, ".~") == 0) {     // `back().~T()`: the lvalue's destructor, as `p[i].~T()`'s
            const Type *d = c->unqualified();
            if (d->isScalar() || (d->isStructOrUnion() && d->isComplete() && !d->hasDestructor())) continue;
            const std::string why = boundDestructor(id, d, s, calls, members);
            if (!why.empty()) return why;
            continue;
        }
        const Member *m = c != nullptr && !name.empty() && name.find_first_of(":~< ") == std::string::npos ? c->unqualified()->findMember(name) : nullptr;
        if (m == nullptr) return "a member of a call's result the binding gives no complete class of a data member of that name";
        if (m->type == nullptr || !(m->type->isScalar() || (!temporary && m->type->isStructOrUnion() && m->type->isComplete())) || m->isBitField() || m->isVolatile)
            return "a data member of a call's result other than a scalar, which the replay reads apart";
        std::unordered_map<std::uint32_t, syntax::NodeId>::const_iterator u = up.find(id.v);
        while (u != up.end() && p_.syntaxTree_.node(u->second).kind == Kind::Paren) u = up.find(u->second.v);
        const Kind by = u != up.end() ? p_.syntaxTree_.node(u->second).kind : Kind::Other;
        if (m->type->isStructOrUnion() && (by == Kind::Binary || by == Kind::Assign || by == Kind::Postfix ||
                                           (by == Kind::Unary && p_.syntaxTree_.text(u->second) != "&")) &&
            calls->count(u->second.v) == 0 && operands.count(u->second.v) == 0 &&
            std::find(memberOperators.begin(), memberOperators.end(), u->second.v) == memberOperators.end() &&
            std::find(resultAssigns.begin(), resultAssigns.end(), u->second.v) == resultAssigns.end())
            return "an operator over a class data member of a call's result, which the walk chooses no operator for";
        if (m->inVirtualBase != nullptr || m->anonUnion != nullptr || m->ambiguous)
            return "a data member of a call's result in a virtual base, an anonymous union or two bases, which the replay reaches apart";
        if (m->access != Access::Public && !p_.accessibleIn(madeClass, std::string(), c, *m))
            return std::string("a data member of a call's result other than public, whose access the replay checks; ") + accessShape(*m, c, madeClass);
        const Signature *d = temporary ? p_.destructorOf(c->unqualified()) : nullptr;     // memberTypeTemporary's rule
        if (d != nullptr && (!d->used || d->access != Access::Public || d->deleted))
            return "a data member of a call's class temporary whose destructor is not public or not used yet";
    }
    for (std::size_t q = 0; q < memberResults.size(); q++) {
        std::size_t chosen = 0;
        const Type *full = nullptr;
        const syntax::NodeId call(memberResults[q]), callee = p_.syntaxTree_.child(call, 0);
        syntax::NodeId of = p_.syntaxTree_.child(callee, 0);
        while (p_.syntaxTree_.node(of).kind == syntax::Kind::Paren) of = p_.syntaxTree_.child(of, 0);
        bool temporary = false;
        const Type *c = resultClass(of, resultOf(of), s, *calls, *members, &temporary);
        const Member *m = c != nullptr && !temporary ? c->unqualified()->findMember(p_.syntaxTree_.text(of).substr(1)) : nullptr;
        const Type *obj = m != nullptr && !m->ambiguous && m->access == Access::Public && m->type->unqualified()->isStructOrUnion() &&
                          !unionType(m->type->unqualified()) && m->type->unqualified()->isComplete()
                          ? (c->isConst() && !m->isMutable ? p_.types_.withConst(m->type) : m->type) : nullptr;
        const std::string &t = p_.syntaxTree_.text(callee);
        const std::string why = obj == nullptr ? std::string("a member call on a public class-typed data member of a call's lvalue result the binding gives no complete class")
                                               : memberCallOn(call, s, *calls, obj, t.substr(1), &chosen, &full);
        if (!why.empty()) return why + "; its callee " + calleeShape(call, s);
        const Type *rt = p_.lookup_.functions_[chosen].returns;
        if (!(rt->isReference() ? rt->referent() : rt)->unqualified()->isScalar() && !rt->isVoid())
            return "a member call on a data member of a call's result, returning a class, whose operators the replay chooses";
        (*calls)[memberResults[q]] = (*calls)[callee.v] = chosen;
        if (full != nullptr) (*members)[memberResults[q]] = (*members)[callee.v] = full;
    }
    for (std::size_t q = 0; q < owned.size(); q++) {     // R5-e: keyed by its `var` node (Typer::boundCall, localBuilt)
        std::size_t chosen = 0;
        const std::string why = ownedLocal(syntax::NodeId(owned[q]), s, *calls, &chosen);
        if (why == NotChosen && castsHeld_ != nullptr) {     // `T x(f(a))`: f is chosen after the walk (requestAll), x then (castsAfter)
            castsHeld_->push_back(owned[q]);
            continue;
        }
        if (!why.empty()) return "a local or a parameter of a class by value, which its constructor builds: " + why;
        if (chosen != static_cast<std::size_t>(-1)) (*calls)[owned[q]] = chosen;
    }
    for (std::size_t q = 0; q < elided.size(); q++) {     // [class.copy]/31: the local is the call's result, the read's constructor no record
        const syntax::NodeId var(elided[q]), v = p_.syntaxTree_.child(var, 0);
        const Type *cls = need(s, p_.declaredTypes_.at(var.v)).type->unqualified();
        const Type *r = calls->count(v.v) != 0 ? p_.lookup_.functions_[calls->at(v.v)].returns : nullptr;
        const Signature *d = cls->isStructOrUnion() ? p_.destructorOf(cls) : nullptr;
        if (r == nullptr || r->isReference() || r->unqualified() != cls || plainsHeld_ == nullptr || (d != nullptr && (d->access != Access::Public || d->deleted)))
            return "a local of a class from a call the walk chose no function returning that class for";
        (*plainsHeld_)[var.v] = cls;
    }
    for (std::size_t q = 0; q < assignedCalls.size(); q++) {     // the call's class temporary: its move assignment's, or const, its copy's
        const syntax::NodeId a(assignedCalls[q]), v = p_.syntaxTree_.child(a, 1);
        const std::map<std::uint32_t, std::size_t>::const_iterator c = calls->find(v.v);
        bool unnamed = false;
        const Type *to = boundObjectType(p_.syntaxTree_.child(a, 0), s, classBound, &unnamed);
        if (to == nullptr) to = fixedLvalueClass(p_.syntaxTree_.child(a, 0));
        const Type *r = c != calls->end() ? p_.lookup_.functions_[c->second].returns : nullptr;
        if (r == nullptr || r->isReference() || to == nullptr || r->unqualified() != to->unqualified())
            return "an operator, an assignment or a return over a class's object; an assignment of a call the walk chose no function of its class for";
        const std::string why = assignOperator(to->unqualified(), !r->isConst(), v, assigns);     // [over.ics.rank]: `const C` binds no `C &&`
        if (!why.empty()) return "an operator, an assignment or a return over a class's object; " + why;
    }
    for (std::size_t q = 0; q < passed.size(); q++) {     // bound by an lvalue reference to its own class: reached, not copied
        const Passed held = { passed[q].first, passed[q].second, passedTypes[q].first, passedTypes[q].second };
        bool requested = false;
        for (std::size_t r = 0; requests != nullptr && r < requests->size(); r++) requested = requested || (*requests)[r].v == held.call;
        if (requested && calls->count(held.call) == 0 && passedHeld_ != nullptr) {     // its function template chosen after the walk (requestAll)
            passedHeld_->push_back(held);
            continue;
        }
        const std::string why = passedFits(*calls, held);
        if (!why.empty()) return why;
    }
    for (std::size_t q = 0; q < conditionals.size(); q++) conditionalCensus_[conditionals[q]]++;
    return std::string();
}

static const char *const doorNames[Templates::Doors] = { "function", "class", "member", "member-template", "dependent-base",
                                                         "sfinae-trial", "sfinae-failed", "alias", "constexpr-ahead", "by-substitution" };

std::string Templates::censusLine() const {
    std::string out = "template-census:";
    for (int d = 0; d < Doors; d++) out += std::string(" ") + doorNames[d] + "=" + std::to_string(census_[d]);
    return out;
}

void Templates::countWhy(Door d, const std::string &why) {
    count(d);
    fallbackCensus_[std::string(doorNames[d]) + ": " + why]++;
}

// R0: a jump with no door is no template's (an ordinary class's held bodies); a bind with none is counted as "other".
void Templates::reentered(const char *what, bool standIn, std::size_t site) const {
    if (!substitute_) return;
    const bool bind = std::string(what) == "bind";
    if (door_ == nullptr && !bind) return;
    const std::string door = door_ == nullptr ? "other" : door_;
    const bool read = standIn || door == "read";
    reentries_[std::string(read ? "read " : "instantiation ") + door + ": " + what]++;
    if (!read && bind && site != static_cast<std::size_t>(-1)) reenteredAt_[site].insert(door);
}

void Templates::countDefault(const TemplateParam &p, bool deduced) const {
    if (p.defBegin == 0) return;
    deducedDefaults_ += deduced ? 1 : 0;
    if (defaultMade_) {
        defaultReport_[std::string("made: ") + (p.isTemplate ? "a template" : p.type == nullptr ? "a type" : "a value") +
                       (deduced ? ", deduced" : ", the class door's list")]++;
        defaultMade_ = false;
        return;
    }
    fallbackCensus_[std::string("default: ") + (p.isTemplate ? "a template" : p.type == nullptr ? "a type" : "a value") +
                    (deduced ? ", deduced" : ", the class door's list")]++;
}

namespace {
// 4d: a trial fold's leaf under the binding - `sizeof` a complete type, a class's static constant - its class made as the replay makes it.
class TrialLeaf : public Templates::FoldLeaf {
public:
    TrialLeaf(Templates *t, const Templates::Substituted *s, std::size_t pos, const Target *target, const Lookup *lookup)
        : why(nullptr), t_(t), s_(s), pos_(pos), target_(target), lookup_(lookup) {}
    bool leaf(const DepExpr *e, long long *out) const {
        const bool size = e->op == DepExpr::SizeofType;
        const Templates::Substitution r = t_->substitute(*s_, e->type, Templates::At{ pos_ });
        const Type *u = r.carried() && r.type != nullptr ? r.type->unqualified() : nullptr;
        if (u != nullptr && u->isReference()) u = u->referent()->unqualified();
        if (u == nullptr) why = size ? "a size of a type the binding does not carry" : "a static member of a class the binding does not carry";
        else if (size && !u->isScalar() && !(u->isStructOrUnion() && u->isComplete())) why = "a size of a type neither scalar nor a complete class";
        else if (!size && !u->isStructOrUnion()) why = "a static member of a type no class";
        if (u == nullptr || why != nullptr) return false;
        const Type::StaticMember *m = size ? nullptr : u->findStaticMember(e->name);
        const bool folded = m != nullptr && m->folded;     // R5: else an enumerator of the class, `enum { value = ... }` (std::function's)
        const auto *c = size || folded ? nullptr : lookup_->enumInClass(u, e->name);
        if (!size && !folded && c == nullptr && !u->isComplete() && t_->held_.count(u) != 0) {     // made below the read, which is made again
            t_->want(u);
            why = "a static member of a class the read holds";
            return false;
        }
        if (!size && !folded && (c == nullptr || c->valueDependent)) { why = "a static member no constant"; return false; }
        *out = size ? u->size(*target_) : folded ? m->value : c->value;
        return true;
    }
    mutable const char *why;
private:
    Templates *t_;
    const Templates::Substituted *s_;
    std::size_t pos_;
    const Target *target_;
    const Lookup *lookup_;
};
}

const Type *Templates::defaultMade(const TemplateDecl &decl, std::size_t i, const std::vector<const Type *> &binding,
                                   const std::vector<long long> &values, long long *value) {
    const TemplateParam &p = decl.params[i];
    const std::string kind = p.isTemplate ? "a template" : p.type == nullptr ? "a type" : "a value";
    const bool read = p.type != nullptr && !p.isTemplate ? p.defExpr != nullptr || p.defValued : p.defPattern != nullptr;
    const char *why = !read ? (p.defUnread != nullptr ? p.defUnread : "not read at its declaration") : nullptr;
    if (why == nullptr && decl.isMember && decl.layered) why = "a member template's, its class's parameters numbered apart";
    Substituted s;     // 4c: a value before it by its index, a template by its name, a type mapped
    for (std::size_t k = 0; why == nullptr && k < i; k++) {
        const TemplateParam &q = decl.params[k];
        if (binding[k] == nullptr) why = "a parameter before it unbound";
        s.values.push_back(k < values.size() ? values[k] : 0);
        if (why != nullptr || q.type != nullptr) continue;
        if (q.isTemplate) {
            std::map<std::string, TemplateDecl>::const_iterator t = templates_.end();
            if (binding[k]->isTemplateName()) t = p_.findTemplate(binding[k]->templateName());
            if (t == templates_.end()) why = "a template parameter before it bound to no template";
            else s.templates[static_cast<int>(k)] = t->first;
            continue;
        }
        s.from.push_back(p_.types_.templateParam(static_cast<int>(k)));
        s.to.push_back(binding[k]);
    }
    const Type *made = nullptr;
    if (why == nullptr && p.isTemplate) {
        made = p.defPattern;
    } else if (why == nullptr && p.type != nullptr) {     // as the replay: the declared type under the binding, the value folded
        made = Parser::paramTypeIn(p, binding), *value = p.defValue;
        if (p.defExpr != nullptr && !foldArg(p.defExpr, s.values, value)) why = "a value over the parameters before it the fold does not carry";
    } else if (why == nullptr) {
        const TrialLeaf leaf(this, &s, p.defBegin, &p_.target_, &p_.lookup_);     // R5: `enable_if<X<T>::value>::type`, its value folded as a trial's
        s.leaf = &leaf;
        const Substitution r = substitute(s, p.defPattern, At{ p.defBegin });
        made = r.type, why = r.why != nullptr && leaf.why != nullptr ? leaf.why : r.why;     // a value the leaf refused, named
        // [temp.deduct]/7: a class the binding carries that lacks the member type named is a failed substitution, said as the replay says it.
        const Type *cls = why != nullptr && std::string(why) == "a member type its class lacks" ? substitute(s, r.at->pointee(), Declared).type : nullptr;
        if (cls != nullptr && cls->isStructOrUnion() && cls->findMember(r.at->tag()) == nullptr &&
            !(cls->isSpecialization() && cls->findStaticMember(r.at->tag()) != nullptr))
            defaultFailure_ = "'" + cls->tag() + "' has no member type called '" + r.at->tag() + "'";
    }
    if (why != nullptr && defaultFailure_.empty()) defaultReport_["replayed: " + kind + ": " + why]++;
    return why == nullptr ? made : nullptr;
}

bool Templates::defaultHeld(const TemplateParam &p, const Type *made, const Type *replayed, long long value, long long replayedValue) {
    if (made == replayed && (p.type == nullptr || p.isTemplate || value == replayedValue)) return true;
    defaultReport_[std::string("replayed: ") + (p.isTemplate ? "a template" : p.type == nullptr ? "a type" : "a value") + ": differ: made " +
                   made->describe() + (p.type != nullptr ? " " + std::to_string(value) : std::string()) + ", replayed " +
                   (replayed != nullptr ? replayed->describe() : std::string("nothing"))]++;
    return false;
}

void Templates::countAhead(const std::string &tag, bool constructor, bool made) {
    if (made) return count(MemberBody);     // its "member: substituted with no replay" beside, as a batch's body
    const std::map<std::string, std::string>::const_iterator c = specializationCensus_.find(tag);
    countWhy(ConstexprAhead, std::string(constructor ? "a constexpr constructor" : "a constexpr member function") + ", its class " +
                                 (c == specializationCensus_.end() ? "not in the census" : c->second.compare(0, 4, "made") == 0 ? "made from the read" : "replayed"));
}

// What a kept pattern signature holds beyond types the binding carries: 1 a `decltype`, 2 a value over the parameters (4d: each
// id holding one into `ids`).
static int patternHolds(const Type *t, int depth = 0, std::vector<const Type *> *ids = nullptr) {
    int held = 0;
    for (; t != nullptr && depth < 64; depth++) {
        if (t->kind() == Kind::DependentExpr) return held | 1;
        if (t->unqualified() != t) { t = t->unqualified(); continue; }
        if (t->kind() == Kind::Function) {
            for (const Type *q : t->params()) held |= patternHolds(q, depth + 1, ids);
            t = t->returns();
            continue;
        }
        if (t->isStructOrUnion()) {
            bool value = false;
            for (std::size_t i = 0; t->isSpecialization() && i < t->templateArgs().size(); i++) {
                const TemplateArg &a = t->templateArgs()[i];
                if (!a.isType && (a.isParam || a.dependentValue || a.expr != nullptr)) held |= 2, value = true;
                if (a.isType) held |= patternHolds(a.type, depth + 1, ids);
                for (const Type *m : a.pack) held |= patternHolds(m, depth + 1, ids);
            }
            if (value && ids != nullptr) ids->push_back(t);
            return held;
        }
        if (t->kind() == Kind::DependentMember || t->kind() == Kind::PackExpansion || t->isPointer() || t->isReference() || t->isArray()) {
            t = t->pointee();
            continue;
        }
        return held;
    }
    return held;
}

std::string Templates::trialShape(const TemplateDecl &decl, bool defaulted) const {
    if (decl.pattern == nullptr) return "no pattern signature kept";
    const int held = patternHolds(decl.pattern);
    return (held & 1) != 0 ? "a 'decltype'" : (held & 2) != 0 ? "a value over the parameters" : defaulted ? "a default" : "types alone";
}

namespace {
// 3R-f: a typedef record's leaf - `T::n` a static constant of the class `s` binds T to: declared, or made at `pos` as the replay
class RecordLeaf : public Templates::FoldLeaf {     // makes it there (`IsPtr<U>::value`, U the read class's own typedef)
public:
    RecordLeaf(Templates *t, const Templates::Substituted *s, std::size_t pos) : why(nullptr), t_(t), s_(s), pos_(pos) {}
    bool leaf(const DepExpr *e, long long *out) const {
        if (e->op != DepExpr::QualifiedParamName) return why = "leaf: no static", false;
        const Templates::Substitution mapped = t_->substitute(*s_, e->type, Templates::Mapped);     // the read class: readStands' map first
        const Templates::Substitution r = mapped.carried() ? mapped : t_->substitute(*s_, e->type, Templates::At{ pos_ });
        const Type *u = r.carried() && r.type != nullptr ? r.type->unqualified() : nullptr;
        const Type::StaticMember *m = u != nullptr && u->isStructOrUnion() ? u->findStaticMember(e->name) : nullptr;
        if (u == nullptr) why = r.why != nullptr ? r.why : "leaf: no class";
        else if (m == nullptr) why = u->isStructOrUnion() ? "leaf: no such static" : "leaf: no class type";
        else if (!m->folded) why = "leaf: a static not folded";
        return m != nullptr && m->folded && ((*out = m->value), true);
    }
    mutable const char *why;
private:
    Templates *t_;
    const Templates::Substituted *s_;
    std::size_t pos_;
};
}

const char *Templates::trialSubstituted(const TemplateDecl &decl, const std::vector<const Type *> &binding,
                                        const std::vector<long long> &values, const Packs &packs, Substituted *s, bool ownLayer) {
    const char *why = decl.isMember && !ownLayer ? "a member template's, its class's parameters numbered apart" : nullptr;
    s->packs = packs;     // as defaultMade's: a value by its index, a template by its name, a type mapped
    for (std::size_t k = 0; why == nullptr && k < decl.params.size(); k++) {
        const TemplateParam &q = decl.params[k];
        s->values.push_back(k < values.size() ? values[k] : 0);
        if (q.isPack || q.type != nullptr) continue;
        if (k >= binding.size() || binding[k] == nullptr) why = "a parameter unbound";
        else if (q.isTemplate) {
            std::map<std::string, TemplateDecl>::const_iterator t = templates_.end();
            if (binding[k]->isTemplateName()) t = p_.findTemplate(binding[k]->templateName());
            if (t == templates_.end()) why = "a template parameter bound to no template";
            else s->templates[static_cast<int>(k)] = t->first;
        } else {
            s->from.push_back(p_.types_.templateParam(static_cast<int>(k)));
            s->to.push_back(binding[k]);
        }
    }
    return why;
}

// A pointer to member or a pack's expansion, whose parts dependentType does not walk (`int (template parameter S::*)`, check-held).
static bool partsUnwalked(const Type *t, int depth = 0) {
    for (; t != nullptr && depth < 64; depth++) {
        if (t->unqualified() != t) { t = t->unqualified(); continue; }
        if (t->isMemberPointer() || t->kind() == Kind::PackExpansion) return true;
        if (t->kind() == Kind::Function) {
            for (const Type *q : t->params())
                if (partsUnwalked(q, depth + 1)) return true;
            t = t->returns();
            continue;
        }
        if (!t->isPointer() && !t->isReference() && !t->isArray()) return false;
        t = t->pointee();
    }
    return false;
}

// The kind of the leaf a trial's signature names that the kernel does not carry, for the census (counts only, no key).
std::string Templates::trialKind(const Type *e) const {
    int tt;
    if (e == nullptr) return "no leaf";
    if (e->kind() == Kind::DependentExpr) return "a 'decltype' (4f's)";
    if (e->kind() == Kind::PackExpansion) return "a pack expansion";
    if (e->isMemberPointer()) return "a pointer to member";
    if (e->isEnumeration()) return "an enumeration of the read";
    if (!e->isStructOrUnion()) return "another kind";
    if (e->dependentLayout()) return "a nested class laid over its parameters";
    if (readIds_.count(e) != 0) return "a class template-id the read cleared";
    if (!e->isSpecialization()) return "a class of the current instantiation";
    if (ttRefName(e->templateName(), &tt)) return "a template template parameter's id";
    return "a class template-id under a declarator";
}

// A leaf Made carries where Declared does not: an id under a declarator, one the read cleared (readId), or `$TT<i>`'s (idUnder
// renames it), laid by the id step.
bool Templates::madeAtUse(const Type *e) const {
    if (e == nullptr) return false;
    const std::string kind = trialKind(e);
    return kind == "a class template-id under a declarator" || kind == "a class template-id the read cleared" ||
           kind == "a template template parameter's id";
}

const char *Templates::formedWhy(const TemplateDecl &decl, const Type *fn) const {
    if (fn == nullptr || fn->kind() != Kind::Function) return "formed: no function type";
    if (!decl.defined) return "formed: a template declared and never defined";
    if (p_.dependentType(fn)) return "formed: a signature still over the parameters";
    if (partsUnwalked(fn)) return "formed: a pointer to member or a pack expansion, its parts the kernel's";
    return mentionsDeduced(fn->returns()) ? "formed: a deduced return type" : nullptr;
}

// The replay's declaration beside the substituted one: its signature, the defaults its list wrote and its bare `noexcept`.
std::string Templates::formedHeld(const TemplateDecl &decl, const Type *formed, const Signature &read) const {
    const Type *const replayed = p_.types_.functionType(read.returns, read.params, read.variadic);
    if (replayed->describe() != formed->describe())
        return "held: differ: formed '" + formed->describe() + "', the replay read '" + replayed->describe() + "'";
    if (!decl.patternDefaults.empty() && p_.pendingDefaults_ != decl.patternDefaults) return "held: differ: the defaults the replay read";
    return p_.patternNoexcept_ != decl.patternNoexcept ? "held: differ: the replay's noexcept" : "held: formed as the replay read it";
}

// A return type's leaf under its cv, pointers and references - where a `decltype` return is.
static const Type *returnLeaf(const Type *r) {
    while (r != nullptr && (r->unqualified() != r || r->isPointer() || r->isReference())) r = r->unqualified() != r ? r->unqualified() : r->isPointer() ? r->pointee() : r->referent();
    return r;
}

// A return `decltype` typed under `s` on the read's signature alone: a parameter named, a member call or access (memberTyped),
// else a scalar prvalue (scalarTyped); why not where the replay must read it.
const char *Templates::decltypeUnder(const Substituted &s, const Type *fn, const Type *leaf, std::size_t pos, const Type **out) {
    const DepExpr *e = leaf->dependentExpr();
    *out = nullptr;
    if (e->op == DepExpr::FunctionParam) {     // `decltype(u)`: the parameter's declared type; `decltype((u))` an lvalue of it
        if (e->index < 0 || static_cast<std::size_t>(e->index) >= fn->params().size()) return "a 'decltype' of a parameter the function lacks";
        const Substitution r = substitute(s, fn->params()[static_cast<std::size_t>(e->index)], At{ pos });
        if (!r.carried() || r.type == nullptr || p_.dependentType(r.type)) return r.why != nullptr ? r.why : "a 'decltype' of a parameter the binding does not carry";
        *out = leaf->dependentIdExpression() ? r.type : p_.types_.referenceTo(r.type->isReference() ? r.type->referent() : r.type);
        return nullptr;
    }
    const bool data = e->op == DepExpr::Member || e->op == DepExpr::Arrow;
    if (data && !leaf->dependentIdExpression()) return "a 'decltype' of a parenthesised member access";
    const bool call = e->op == DepExpr::Call && e->kids.size() == 1 && (e->kids[0]->op == DepExpr::Member || e->kids[0]->op == DepExpr::Arrow);
    return data || call ? memberTyped(s, fn, e, pos, out) : scalarTyped(s, fn, e, pos, out);
}

// A prvalue of arithmetic or pointer type the read's signature types alone - a literal, `sizeof`, `T()`, a cast to a scalar, a
// parameter or member read, and the built-in arithmetic, comparisons and logic over arithmetic operands no enumeration.
const char *Templates::scalarTyped(const Substituted &s, const Type *fn, const DepExpr *e, std::size_t pos, const Type **out) {
    *out = nullptr;
    const Type *t = nullptr;
    const char *why = nullptr;
    const bool member = e->op == DepExpr::Member || e->op == DepExpr::Arrow ||
                        (e->op == DepExpr::Call && e->kids.size() == 1 && (e->kids[0]->op == DepExpr::Member || e->kids[0]->op == DepExpr::Arrow));
    if (e->op == DepExpr::Literal) t = e->type;
    else if (member) why = memberTyped(s, fn, e, pos, &t);
    else if (e->op == DepExpr::FunctionParam || e->op == DepExpr::SizeofType || e->op == DepExpr::SizeofExpr ||
             ((e->op == DepExpr::CastList && e->kids.empty()) || ((e->op == DepExpr::Cast || e->op == DepExpr::StaticCast) && e->kids.size() == 1))) {
        const DepExpr *operand = e->op == DepExpr::SizeofExpr && e->kids.size() == 1 ? e->kids[0] : e;
        Substitution r = { nullptr, "a 'decltype' operand of no shape decided alone", nullptr };
        if (operand->op == DepExpr::FunctionParam && operand->index >= 0 && static_cast<std::size_t>(operand->index) < fn->params().size())
            r = substitute(s, fn->params()[static_cast<std::size_t>(operand->index)], At{ pos });
        else if (operand->op != DepExpr::FunctionParam && operand->type != nullptr) r = substitute(s, operand->type, At{ pos });
        if (!r.carried() || r.type == nullptr || p_.dependentType(r.type)) return r.why != nullptr ? r.why : "a 'decltype' operand the binding does not carry";
        t = r.type->isReference() ? r.type->referent() : r.type;
        if (e->op == DepExpr::SizeofType || e->op == DepExpr::SizeofExpr) {     // [expr.sizeof]/1: a complete object type
            if (!t->unqualified()->isScalar() && !(t->unqualified()->isStructOrUnion() && t->unqualified()->isComplete())) return "a 'decltype' of a size of a type neither scalar nor a complete class";
            t = p_.types_.get(p_.target_.sizeType());
        } else if (e->op == DepExpr::CastList || e->op == DepExpr::Cast || e->op == DepExpr::StaticCast) {
            const Type *from = nullptr;
            if (e->op != DepExpr::CastList && scalarTyped(s, fn, e->kids[0], pos, &from) != nullptr) return "a 'decltype' of a cast from an operand not decided alone";
            const bool fromNumber = from == nullptr || from->isArithmetic();
            if (r.type->isReference() || !(t->unqualified()->isArithmetic() ? fromNumber : t->unqualified()->isPointer() && e->op == DepExpr::Cast && from != nullptr &&
                                            ((from->isInteger() && !from->isEnumeration()) || from->isPointer())))
                return "a 'decltype' of a cast the read would rank";
        }
    } else if (e->op == DepExpr::Operator && (e->kids.size() == 1 || e->kids.size() == 2)) {
        const Type *a = nullptr, *b = nullptr;
        if (scalarTyped(s, fn, e->kids[0], pos, &a) != nullptr || (e->kids.size() == 2 && scalarTyped(s, fn, e->kids[1], pos, &b) != nullptr))
            return "a 'decltype' of an operator over an operand not decided alone";
        const bool numbers = a->isArithmetic() && !a->isEnumeration() && (b == nullptr || (b->isArithmetic() && !b->isEnumeration()));
        const std::string &c = e->code;
        if (numbers && b == nullptr && (c == "ng" || c == "ps")) t = p_.promote(a);
        else if (numbers && b != nullptr && (c == "pl" || c == "mi" || c == "ml" || c == "dv")) t = p_.usualArithmetic(a, b);
        else if (numbers && (c == "nt" || (b != nullptr && (c == "lt" || c == "gt" || c == "le" || c == "ge" || c == "eq" || c == "ne" || c == "aa" || c == "oo"))))
            t = p_.types_.get(Kind::Bool);
        else return "a 'decltype' of an operator the read would rank";
    } else return "a 'decltype' of no shape decided alone";
    if (why != nullptr) return why;
    if (t == nullptr || p_.dependentType(t)) return "a 'decltype' operand the binding does not carry";
    t = t->isReference() ? t->referent() : t;
    if (!t->unqualified()->isScalar()) return "a 'decltype' operand of no scalar type";
    *out = t->unqualified();     // [basic.lval]/4: a prvalue of no class has no cv
    return nullptr;
}

// `decltype(t.f())` or `decltype(T().f())`, `decltype(t.x)`: the member call's return or the data member's declared type.
const char *Templates::memberTyped(const Substituted &s, const Type *fn, const DepExpr *e, std::size_t pos, const Type **out) {
    *out = nullptr;
    const bool data = e->op == DepExpr::Member || e->op == DepExpr::Arrow;     // `decltype(t.x)`: the member's declared type
    const DepExpr *access = data ? e : e->op == DepExpr::Call && e->kids.size() == 1 ? e->kids[0] : nullptr;
    if (access == nullptr || (access->op != DepExpr::Member && access->op != DepExpr::Arrow) || access->kids.empty())
        return "a 'decltype' of no member call without arguments";
    const DepExpr *object = access->kids[0];
    Substitution r = { nullptr, "a 'decltype' over an object neither a function parameter nor `T()`", nullptr };
    if (object->op == DepExpr::FunctionParam && object->index >= 0 && static_cast<std::size_t>(object->index) < fn->params().size())
        r = substitute(s, fn->params()[static_cast<std::size_t>(object->index)], At{ pos });
    else if (object->op == DepExpr::CastList && object->kids.empty() && access->op == DepExpr::Member)
        r = substitute(s, object->type, At{ pos });
    if (!r.carried() || r.type == nullptr) return r.why != nullptr ? r.why : "a 'decltype' over an object the binding does not carry";
    const Type *o = r.type->isReference() ? r.type->referent() : r.type;
    if (access->op == DepExpr::Arrow) o = o->unqualified()->isPointer() ? o->unqualified()->pointee() : nullptr;
    const Type *cls = o != nullptr ? o->unqualified() : nullptr;
    if (cls == nullptr || !cls->isStructOrUnion() || !cls->isComplete() || p_.dependentType(cls)) return "a 'decltype' over an object no complete class";
    if (o != cls && o != p_.types_.withConst(cls)) return "a 'decltype' over a volatile object";
    if (data) return o != cls ? "a 'decltype' of a data member over a const object, which the read takes as const" : memberDeclared(cls, access->name, out);
    const std::string key = cls->tag() + "::" + access->name;
    const std::vector<std::size_t> *set = p_.lookup_.overloadsOf(key);
    if (set == nullptr || set->size() != 1 || memberTemplates_.count(key) != 0) return "a 'decltype' of a member call not one function";
    const Signature &f = p_.lookup_.functions_[(*set)[0]];
    if (!f.params.empty() || f.variadic || f.refThis != RefQual::None || f.deleted || f.access != Access::Public || f.returns == nullptr ||
        (o->isConst() && !f.constThis && !f.isStaticMember) || p_.dependentType(f.returns) ||
        (f.returns->unqualified() != f.returns && !f.returns->isStructOrUnion()))
        return "a 'decltype' of a member call the read would rank";
    *out = f.returns;
    return nullptr;
}

// [dcl.type.simple]/4: `decltype(t.x)` is x's declared type - a public data member the class wrote itself, cv-free, not
// a bit-field, a reference or in a union of its own.
const char *Templates::memberDeclared(const Type *cls, const std::string &name, const Type **out) const {
    const Member *m = cls->findMember(name);
    if (m == nullptr || cls->findStaticMember(name) != nullptr || p_.lookup_.overloadsOf(cls->tag() + "::" + name) != nullptr)
        return "a 'decltype' of a member access no data member";
    if (m->access != Access::Public || m->declaredIn != nullptr || m->inVirtualBase != nullptr || m->ambiguous || m->anonUnion != nullptr ||
        m->width != 0 || m->type == nullptr || m->type->unqualified() != m->type || m->type->isReference() || p_.dependentType(m->type))
        return "a 'decltype' of a data member the read would rank";
    *out = m->type;
    return nullptr;
}

std::string Templates::sfinaeSubstituted(const TemplateDecl &decl, const std::vector<const Type *> &binding,
                                         const std::vector<long long> &values, const Packs &packs, std::size_t pos,
                                         const Type **formed) {
    Substituted s;     // R5 step 2: a member template's pattern not layered has its class bound already, its own parameters from 0
    const char *why = trialSubstituted(decl, binding, values, packs, &s, !decl.layered);
    const TrialLeaf leaf(this, &s, pos, &p_.target_, &p_.lookup_);     // a value over the parameters folded as valueTrial folds it
    s.leaf = &leaf;
    std::string failed;
    const Type *at = nullptr;
    *formed = nullptr;
    if (why == nullptr) {
        try {
            // A qualifier's class not yet made, or an id under a declarator (Declared lays the outermost only): made at the use, as
            // the replay makes it reading the id, in the caller's trial.
            const Type *const dt = decl.pattern->kind() == Kind::Function ? returnLeaf(decl.pattern->returns()) : nullptr;
            const Type *typed = nullptr;     // 4f: a return `decltype` typed under the binding is the map's, as an id made at first need
            const char *const untyped = dt != nullptr && dt->dependentExpr() != nullptr ? decltypeUnder(s, decl.pattern, dt, pos, &typed) : nullptr;
            if (typed != nullptr) s.needed.push_back(std::make_pair(dt, typed));
            Substitution r = untyped != nullptr ? Substitution{ nullptr, untyped, dt } : substitute(s, decl.pattern, Declared);
            if (!r.carried() && (std::string(r.why) == "a member type whose class the binding does not carry" ||
                                 (std::string(r.why) == "a type over the parameters the binding does not carry" && madeAtUse(r.at))))
                r = substitute(s, decl.pattern, At{ pos });
            why = r.carried() ? formedWhy(decl, r.type) : r.why;
            at = r.at;
            if (why == nullptr) *formed = r.type;
            const Type *cls = nullptr;
            if (!r.carried() && r.at != nullptr && r.at->kind() == Kind::DependentMember) {
                const Substitution q = substitute(s, r.at->pointee(), Declared);
                if (q.carried() && q.type != nullptr && !p_.dependentType(q.type)) cls = q.type->unqualified();
            }
            // [temp.deduct]/8: a complete class the binding carries that lacks the member type named (said as the replay says
            // it), or a qualifier that is no class at all.
            if (cls != nullptr && cls->isStructOrUnion() && cls->isComplete() && cls->findMember(r.at->tag()) == nullptr &&
                !(cls->isSpecialization() && cls->findStaticMember(r.at->tag()) != nullptr))
                failed = "'" + cls->tag() + "' has no member type called '" + r.at->tag() + "'";
            else if (cls != nullptr && !cls->isStructOrUnion() && !cls->isTemplateName())
                failed = "a qualifier that is no class has no member type called '" + r.at->tag() + "'";
        } catch (const SubstitutionFailure &) {     // [temp.deduct]/8: a class made at the use that cannot be made; the trial puts back
            sfinaeReport_["substituted: a class made at the use failed"]++;     // what its read left, and a refusal is re-raised there
            throw;
        }
    }
    const std::string kind = why != nullptr && std::string(why) == "a type over the parameters the binding does not carry" ? ": " + trialKind(at) : "";
    sfinaeReport_[!failed.empty() ? std::string("substituted: a failed substitution") : *formed != nullptr ?
                  std::string("substituted: formed, declared from the substituted signature") : std::string("re-read: ") + why + kind]++;
    return failed;
}

void Templates::valueTrial(const TemplateDecl &decl, const std::vector<const Type *> &binding, const std::vector<long long> &values,
                           const Packs &packs, std::size_t pos, std::vector<std::string> *keys) {
    Substituted s;
    const char *why = trialSubstituted(decl, binding, values, packs, &s);
    std::vector<const Type *> ids;
    if (why == nullptr) patternHolds(decl.pattern, 0, &ids);
    const TrialLeaf leaf(this, &s, pos, &p_.target_, &p_.lookup_);
    try {
        for (std::size_t i = 0; why == nullptr && i < ids.size(); i++) {
            std::string name;
            std::vector<TemplateArg> args;
            if (!idUnder(s, ids[i], &name, &args)) why = "a class template-id the kernel does not lay";
            for (std::size_t k = 0; why == nullptr && k < args.size(); k++) {
                TemplateArg &a = args[k];
                const bool value = !a.isType && !a.isPack && !a.isTemplate && (a.isParam || a.dependentValue || a.expr != nullptr);
                if (value && !argValued(s, &a, &leaf)) why = leaf.why != nullptr ? leaf.why : "a value the fold does not carry";
                else if (!value && !argUnder(s, &a, false)) why = "an argument beside it the binding does not carry";
            }
            if (why == nullptr) keys->push_back(specializationKey(name, args));
        }
    } catch (const SubstitutionFailure &) {
        why = "a class the leaf made failed to substitute";
    }
    valueReport_[why == nullptr ? std::string("folded: a function template") : std::string("replayed: ") + why]++;
    if (why != nullptr) keys->clear();
}

void Templates::valueHeld(const std::vector<std::string> &keys, bool replayed) {
    for (const std::string &k : keys)
        if (p_.lookup_.findTypedef(k) == nullptr) {
            valueReport_[replayed ? "held: differ: " + k + " not made by the replay" : std::string("held: not, the replay failed before it")]++;
            return;
        }
    valueReport_[replayed ? "held: the replay's constant" : "held: the replay's constant, the replay failed"]++;
}

void Templates::holdBodies(std::size_t mark) {
    if (!checkBodies_) return;
    const std::size_t made = p_.syntaxTree_.size();
    if (bodySeen_.size() < made + 1) bodySeen_.resize(made + 1, 0);
    for (std::size_t i = mark + 1; i <= made; i++) {
        const syntax::NodeId id(static_cast<std::uint32_t>(i));
        const std::uint32_t parts = p_.syntaxTree_.node(id).count, at = p_.syntaxTree_.node(id).loc;
        if (p_.syntaxTree_.node(id).kind != syntax::Kind::Function || p_.syntaxTree_.node(id).dead || bodySeen_[i] != 0) continue;
        // A declaration has no block; a function try block's body is its `try`.
        bool body = false;
        for (std::uint32_t c = 0; c < parts; c++) {
            const syntax::Kind k = p_.syntaxTree_.node(p_.syntaxTree_.child(id, c)).kind;
            body = body || k == syntax::Kind::Block || k == syntax::Kind::Try;
        }
        if (!body) continue;
        bodySeen_[i] = 1;
        // The signature kept at the declaration, against this replay's parameters: one `var` for one.
        std::uint32_t vars = 0;
        while (vars < parts && p_.syntaxTree_.node(p_.syntaxTree_.child(id, vars)).kind == syntax::Kind::Var) vars++;
        for (std::map<std::string, std::vector<TemplateDecl> >::const_iterator t = fnTemplates_.begin(); t != fnTemplates_.end(); ++t)
            for (std::size_t k = 0; k < t->second.size(); k++)
                if (t->second[k].signature.valid() && p_.syntaxTree_.node(t->second[k].signature).loc == at) {
                    signatureTally_[0]++;
                    signatureTally_[1] += p_.syntaxTree_.node(t->second[k].signature).count == vars;
                }
        const std::map<std::uint32_t, syntax::NodeId>::const_iterator held = bodyOnce_.find(at);
        if (held == bodyOnce_.end()) { bodyOnce_[at] = id; bodyTally_[0]++; continue; }
        const int d = p_.syntaxTree_.differs(held->second, id);
        bodyTally_[1 + d]++;
        if (d == 2) bodyShapes_.insert(at);
    }
}

static const char *const readDoorNames[] = { "functions", "class-members", "out-of-line", "partial-members", "aliases", "member-templates" };

// One read's verdict: a body's `function` node with a block made after `mark`, or the reason there is none - noted at token `at`.
void Templates::tallyRead(ReadDoor door, std::size_t mark, std::string why, bool wantsBody, std::size_t at) {
    syntax::NodeId read;
    for (std::size_t i = p_.syntaxTree_.size(); wantsBody && why.empty() && i > mark && !read.valid(); i--) {
        const syntax::NodeId id(static_cast<std::uint32_t>(i));
        if (p_.syntaxTree_.node(id).kind != syntax::Kind::Function) continue;
        for (std::uint32_t c = 0; c < p_.syntaxTree_.node(id).count; c++)
            if (p_.syntaxTree_.node(p_.syntaxTree_.child(id, c)).kind == syntax::Kind::Block) read = id;
    }
    if (wantsBody && why.empty() && !read.valid()) why = "the read made no function with a block";
    if (!why.empty()) {
        const std::string named = why;     // the place's note keeps the names; the census's one reason for every name takes them out
        for (std::size_t a = why.find('\''), b; a != std::string::npos && (b = why.find('\'', a + 1)) != std::string::npos; a = why.find('\'', a + 2))
            why.replace(a + 1, b - a - 1, "");
        declUnread_[door][why.substr(0, 100)]++;
        p_.syntaxTree_.noteUnread(p_.tokens_[at < p_.tokens_.size() ? at : 0].pos, std::string(readDoorNames[door]) + ": " + named.substr(0, 160));
        return;
    }
    if (wantsBody) declRead_[door].push_back(read);
    if (wantsBody && door == ReadMember) memberTemplateRead_.insert(at);
    if (wantsBody && (door == ReadFunction || ((substitute_ || checkBodies_) && (door == ReadClass || door == ReadPartial)))) readBody_[at] = read;
    if (wantsBody && door == ReadOutOfLine && readOutSymbol_.count(at) != 0) readBody_[at] = read;
    if (wantsBody) p_.syntaxTree_.noteRead(read);
    else declTally_[door][0]++;
}

void Templates::readDeclaration(const TemplateDecl &decl, ReadDoor door, std::size_t which) {
    // The class doors read with no flag, as the function door (commit 5), and never from inside a read.
    if (door != ReadFunction && p_.patternUses_) return;
    // An out-of-line constructor, destructor or member template is read only bound to its class door's read (cx-m86f, cx-m86t).
    if (door == ReadOutOfLine && (decl.outOfLine[which].constructor || decl.outOfLine[which].destructor || decl.outOfLine[which].memberTemplate) &&
        (!substitute_ || readShift_ != 0 || !decl.outOfLine[which].nested.empty() || readEntries_.count(decl.afterParams) == 0)) return;
    const DoorAt reading(this, "read");
    const bool partial = door == ReadPartial;
    const std::vector<TemplateParam> &params = partial ? decl.partials[which].params : decl.params;
    std::string why;
    SubstitutionFailure raise;      // R4-a: the read's first name found nowhere, raised after the restore
    std::vector<const Type *> binding;
    for (std::size_t i = 0; i < params.size(); i++) {
        binding.push_back(arity_ != nullptr && params[i].isPack ? nullptr : p_.types_.templateParam(static_cast<int>(i)));
    }
    const std::size_t mark = p_.syntaxTree_.size(), resume = p_.at_;
    bool tallied = false, ownTally = false;     // ownTally: a member template's read tallied its body itself
    // What the read tallies, as it stood: a read made again (makeWanted) is counted once.
    const bool outermost = !p_.patternUses_;
    std::vector<std::size_t> hadRead;
    std::vector<long> hadTally;
    std::vector<std::map<std::string, int> > hadUnread;
    for (int d = 0; outermost && d < ReadDoors; d++) {
        hadRead.push_back(declRead_[d].size());
        hadTally.push_back(declTally_[d][0]);
        hadUnread.push_back(declUnread_[d]);
    }
    const std::pair<std::size_t, std::size_t> hadNotes = p_.syntaxTree_.noted();
    const std::map<std::string, long> hadDefaults = outermost ? defaultReport_ : std::map<std::string, long>();
    const std::map<std::string, long> hadFallback = outermost ? fallbackCensus_ : std::map<std::string, long>();
    const long hadDeduced = deducedDefaults_;
    if (outermost) { wanted_.clear(); held_.clear(); }
    {
        // The read's own layer: its signature, its typedefs and a function specialization it asks for are found in it, and go with it.
        Lookup::Layer layer = p_.lookup_.pushLayer();
        const std::size_t hadSpecializations = specializations_.size();
        const int hadTemps = p_.refTemps_;      // its temporaries' numbers too: a `$chain4` label is the replay's to number
        const std::map<std::string, std::size_t> hadMemberTemplates = memberTemplateMade_;
        const std::map<std::string, std::vector<Owed> > hadOwed = owedBodies_;
        // The pattern is no function: what its read writes - definition, static locals, literals - is a program of its own.
        Program pattern;
        Program *const into = p_.current_, *const wasUnit = p_.unit_;
        pattern.module.data.dialect = into->module.data.dialect;
        struct Back { Parser *p; Program *into, *unit; ~Back() { p->current_ = into; p->unit_ = unit; } } back = { &p_, into, wasUnit };
        if (p_.unit_ == nullptr) p_.unit_ = into;
        const Parser::FunctionState outer = p_.captureFunctionState();
        const std::vector<std::string> wasStack = p_.namespaceStack_;
        // An instantiation leaves its function parameter pack's written name in packs_ (packParameter): `args` there is not this read's.
        const std::map<std::string, PackBinding> wasPacks = p_.packs_;
        p_.packs_.clear();
        const bool wasBody = p_.patternBody_, wasUses = p_.patternUses_;
        // What a class's read sets and a refusal thrown through it leaves set.
        const std::vector<const Type *> wasClasses = p_.classStack_;
        const Type *const wasClass = p_.currentClass_;
        const std::string wasInline = p_.inlineOwner_, wasTag = p_.classInstantiationTag_, wasOf = p_.classInstantiationOf_;
        const std::string wasNamespace = p_.instantiatingNamespace_, wasName = p_.instantiatingName_;
        const auto wasArgs = p_.instantiatingArgs_;
        const auto wasParams = p_.instantiatingParams_;
        const auto wasBinding = p_.instantiatingBinding_;
        const auto wasValues = p_.instantiatingValues_;
        const auto wasHeld = p_.heldForSpecialization_;
        const bool wasDeferring = p_.deferSpecializationBodies_, wasReplaying = p_.replayingInline_, wasInArgs = p_.inTemplateArgs_;
        std::vector<Shadow> undo;
        p_.clearFunctionState();
        Type::nameDependentSizes(true);
        classDoor_ = door != ReadFunction;
        try {
            Parser::Trial trial(&p_);
            const std::vector<long long> values(binding.size(), 0);
            if (door == ReadFunction || door == ReadAlias || door == ReadMember)
                bindTemplateParameters(params, binding, values, arity_ != nullptr ? *arity_ : Packs(), &undo);
            p_.patternOnly_ = p_.patternBody_ = p_.patternUses_ = true;
            p_.namespaceStack_ = Parser::namespacePathStack(decl.ns);
            p_.current_ = &pattern;
            if (door == ReadFunction) {
                p_.at_ = decl.afterParams;
                reentered("jump: a function template's definition");
                struct LogBack { Parser *p; std::vector<FrameEvent> *was; ~LogBack() { p->frameLog_ = was; } } logBack = { &p_, p_.frameLog_ };
                const std::size_t key = decl.afterParams + readShift_;
                if (substitute_ && outermost) { readFrames_[key].clear(); p_.frameLog_ = &readFrames_[key]; }
                p_.topLevel(pattern);
                if (substitute_ && outermost && !pattern.functions.empty()) keepRead(key, pattern.functions.back());     // the definition: what else the read writes is data
            } else if (door == ReadMember) {
                const std::vector<TemplateArg> args = argumentsFromBinding(params, binding, values, arity_ != nullptr ? *arity_ : Packs(params.size()));
                const std::string display = specializationKey(decl.isConstructor ? decl.ownerLocal : decl.name, args);
                const bool keep = substitute_ && outermost && decl.classParams.empty() && decl.classBinding.empty();     // an ordinary class's: kept as a member's
                struct FramesBack { Parser *p; std::map<std::size_t, std::vector<FrameEvent> > *was; ~FramesBack() { p->bodyFrames_ = was; } } framesBack = { &p_, p_.bodyFrames_ };
                std::map<std::size_t, std::vector<FrameEvent> > shifted;     // its own pack's length's: logged at the body, kept at its key
                if (keep && readShift_ != 0) { shifted[decl.afterParams]; p_.bodyFrames_ = &shifted; }
                else if (keep) { readFrames_[decl.afterParams].clear(); p_.bodyFrames_ = &readFrames_; }
                const std::size_t fnsHad = pattern.functions.size();
                replayMemberTemplate(decl, display, decl.ownerTag + "::" + display, args, nullptr, false);
                if (keep && pattern.functions.size() > fnsHad) keepRead(decl.afterParams + readShift_, pattern.functions.back());
                if (keep && readShift_ != 0) readFrames_[decl.afterParams + readShift_].swap(shifted[decl.afterParams]);
            } else if (door == ReadAlias) {
                p_.at_ = decl.aliasAt;
                reentered("jump: an alias's type-id");
                Parser::StorageClass sc;
                Parser::Qualifiers quals;
                const Type *base = p_.specifiers(&sc, &quals);
                p_.declarator(base, true);
            } else {
                // The class over its own parameters, under a tag of this read alone; `C<T>` finds it while the read lasts.
                const Packs packs = arity_ != nullptr ? *arity_ : Packs(params.size());
                const std::vector<TemplateArg> args = argumentsFromBinding(params, binding, values, packs);
                // Keyed as its own members write it: `Box<T, N>` is `Box<$T0,$P1>`, `Counted<Ns...>` is `Counted<{$T0...}>`.
                std::vector<TemplateArg> written = args;
                for (std::size_t i = 0; i < written.size(); i++)
                    if (params[i].isPack && arity_ != nullptr) continue;     // classArity's: the pack's members
                    else if (params[i].isPack) { written[i].pack.assign(1, binding[i]); written[i].expandsParam = static_cast<int>(i); }
                    else if (!written[i].isType) { written[i].isParam = true; written[i].paramIndex = static_cast<int>(i); }
                const std::string tag = specializationKey(decl.name, written);
                std::vector<Parser::PendingBody> bodies;
                const std::string readTag = tag + "$read" + std::to_string(readSerial_++);
                // From its head on, not from its end, so a member's declaration and its replayed definition see one class;
                // a partial's key is its written arguments over its own parameters (`pair<const $T0,$T1>`), none past a pack.
                std::string own = tag;
                if (partial) {
                    std::vector<TemplateArg> written;
                    for (const TemplateDecl::Partial::Arg &w : decl.partials[which].args) {
                        TemplateArg a;
                        a.isType = w.isType; a.type = w.type; a.isParam = w.isParam;
                        a.paramIndex = static_cast<int>(w.param); a.value = w.value;
                        if (w.isPackExpansion) own.clear();
                        written.push_back(a);
                    }
                    if (!own.empty()) own = specializationKey(decl.name, written);
                }
                if (!own.empty()) { readingTag_ = own; readingRead_ = readTag; }
                std::vector<Parser::MemberRecord> order;     // R3 3R-a: the body's declarations, in order, as the parser read them
                std::map<std::size_t, std::vector<Parser::MemberRecord> > nestedOrder;     // 3R-g: each nested body's, by its key
                struct OrderBack { Parser *p; std::vector<Parser::MemberRecord> *was; std::map<std::size_t, std::vector<Parser::MemberRecord> > *nested;
                                   ReadHead *head;
                                   ~OrderBack() { p->memberLog_ = was; p->nestedLogs_ = nested; p->readHead_ = head; } }
                    orderBack = { &p_, p_.memberLog_, p_.nestedLogs_, p_.readHead_ };
                if (substitute_ && outermost && door != ReadOutOfLine) {
                    ReadHead &head = readHeads_[(partial ? decl.partials[which].bodyAt : decl.afterParams) + readShift_];     // 3R-j
                    head = ReadHead();
                    p_.readHead_ = &head;
                    p_.memberLog_ = &order;
                    p_.nestedLogs_ = &nestedOrder;
                    p_.memberLogFrom_ = partial ? decl.partials[which].bodyAt : decl.afterParams;
                }
                // An out-of-line member's read binds to the class door's read of its class: its entries put back, its class the one.
                const std::map<std::size_t, ReadEntries>::const_iterator entries =
                    door == ReadOutOfLine && substitute_ && outermost && readShift_ == 0 && !own.empty() && decl.outOfLine[which].nested.empty() &&
                    readClass_.count(decl.afterParams) != 0 ? readEntries_.find(decl.afterParams) : readEntries_.end();
                const Type *made = nullptr;
                if (entries != readEntries_.end()) {
                    bindTemplateParameters(params, binding, values, packs, &undo);
                    putEntries(entries->second);
                    made = readClass_[decl.afterParams];
                    readingRead_ = readMembers_[decl.afterParams].first;
                } else {
                    made = readClassBody(decl, readTag, partial, partial ? decl.partials[which].bodyAt : decl.afterParams,
                                         args, params, binding, values, packs, &bodies, &undo);
                }
                if (!own.empty()) readPattern_[own] = made;
                // Slice 3b: its member functions too, the read's tag beside them, before the layer they are declared in pops.
                if ((substitute_ || checkBodies_) && outermost && door != ReadOutOfLine) {
                    const std::size_t key = (partial ? decl.partials[which].bodyAt : decl.afterParams) + readShift_;
                    readClass_[key] = made, readEnd_[key] = lastReadEnd_;
                    readOwn_[key] = own;
                    if (substitute_ && !partial) keepEntries(key, layer.sizes);
                    if (partial) readPartials_.insert(made);
                    std::pair<std::string, std::vector<Signature> > &kept = readMembers_[key];
                    kept.first = readTag;
                    kept.second.clear();
                    for (std::size_t f = layer.sizes.functions; f < p_.lookup_.functions_.size(); f++)
                        if (p_.lookup_.functions_[f].owner == readTag) kept.second.push_back(p_.lookup_.functions_[f]);
                    std::vector<std::pair<Parser::PendingBody, std::string> > &held = readBodies_[key];
                    held.clear();
                    for (const Parser::PendingBody &b : bodies)
                        held.push_back(std::make_pair(b, b.which < p_.lookup_.functions_.size() ? p_.lookup_.functions_[b.which].symbol : std::string()));
                    readTypedefs_[key] = memberTypedefs(readTag, decl.name, layer.sizes.typedefs);
                    keepNested(order, readTag, nestedOrder, held, layer.sizes.functions, layer.sizes.typedefs);
                    readOrder_[key].swap(order);
                }
                p_.replayingInline_ = true;
                if (door == ReadOutOfLine) {
                    p_.at_ = decl.outOfLine[which].start;
                    reentered("jump: a member defined out of line");
                    const std::size_t start = decl.outOfLine[which].start, fnsHad = pattern.functions.size();
                    struct LogBack { Parser *p; std::vector<FrameEvent> *was; ~LogBack() { p->frameLog_ = was; } } logBack = { &p_, p_.frameLog_ };
                    readOutSymbol_.erase(start);
                    const TemplateDecl::OutOfLine &o = decl.outOfLine[which];
                    if (entries != readEntries_.end()) readFrames_[start].clear();
                    if (entries != readEntries_.end() && !o.constructor && !o.destructor && !o.memberTemplate) p_.frameLog_ = &readFrames_[start];
                    const TemplateDecl *record = nullptr;     // a member template: the record the class door's read declared, defined by o
                    const std::map<std::string, std::vector<TemplateDecl> >::const_iterator set =
                        o.memberTemplate ? memberTemplates_.find(readingRead_ + "::" + o.member) : memberTemplates_.end();
                    for (std::size_t k = 0; set != memberTemplates_.end() && k < set->second.size(); k++)
                        if (set->second[k].defined && set->second[k].afterParams == o.ownAfter) record = &set->second[k];
                    if (o.memberTemplate) {
                        ownTally = true;
                        if (record == nullptr) throw SubstitutionFailure("a member template its class's read did not declare");
                        const TemplateDecl mt = *record;
                        readMemberTemplateLengths(mt, params.size(), &pattern, true);
                    } else if (o.constructor || o.destructor) {     // shaped as one held in its class, from the `Box` after `Box<T>::`
                        struct FramesBack { Parser *p; std::map<std::size_t, std::vector<FrameEvent> > *was; ~FramesBack() { p->bodyFrames_ = was; } } framesBack = { &p_, p_.bodyFrames_ };
                        Parser::PendingBody held;
                        held.tag = readingRead_; held.start = start; held.local = o.member; held.which = Parser::PendingBody::npos();
                        held.key = o.constructor ? Parser::constructorKey(readingRead_) : Parser::destructorKey(readingRead_);
                        p_.bodyFrames_ = &readFrames_;
                        p_.replayInlineBodies(std::vector<Parser::PendingBody>(1, held));
                    } else {
                        p_.topLevel(pattern);
                    }
                    if (entries != readEntries_.end() && !o.memberTemplate && pattern.functions.size() > fnsHad) {
                        keepRead(start, pattern.functions.back());
                        readOutSymbol_[start] = pattern.functions.back().symbol();
                    }
                }
                // Each held member body is a read of its own: one refused leaves the others read.
                for (std::size_t b = 0; door != ReadOutOfLine && b < bodies.size(); b++) {
                    const std::size_t from = p_.syntaxTree_.size();
                    std::string refused;
                    // Its frame steps logged as the replay logs a member's, inside replayInlineBodies' own frame.
                    struct FramesBack { Parser *p; std::map<std::size_t, std::vector<FrameEvent> > *was; ~FramesBack() { p->bodyFrames_ = was; } } framesBack = { &p_, p_.bodyFrames_ };
                    std::map<std::size_t, std::vector<FrameEvent> > shifted;     // classArity's: logged at the body, kept at its key
                    if ((substitute_ || checkBodies_) && outermost && readShift_ != 0) { shifted[bodies[b].start]; p_.bodyFrames_ = &shifted; }
                    else if (substitute_ && outermost) { readFrames_[bodies[b].start].clear(); p_.bodyFrames_ = &readFrames_; }
                    const std::size_t fnsHad = pattern.functions.size();
                    try {
                        Parser::Trial one(&p_);
                        p_.replayInlineBodies(std::vector<Parser::PendingBody>(1, bodies[b]));
                        if (substitute_ && outermost && pattern.functions.size() > fnsHad) keepRead(bodies[b].start + readShift_, pattern.functions.back());
                    } catch (const SubstitutionFailure &f) {
                        refused = f.why;
                        if (f.lookup && !raise.lookup) raise = f;
                    }
                    p_.current_ = &pattern;
                    if (readShift_ != 0) readFrames_[bodies[b].start + readShift_].swap(shifted[bodies[b].start]);
                    tallyRead(door, from, refused, true, bodies[b].start + readShift_);
                }
                if (door != ReadOutOfLine) readMemberTemplates(readTag, params.size(), &pattern, (substitute_ || checkBodies_) && outermost && arity_ == nullptr);
                tallied = door != ReadOutOfLine || ownTally;
            }
        } catch (const SubstitutionFailure &f) {
            why = (door == ReadFunction || door == ReadAlias || door == ReadMember || tallied ? "" : "the class: ") + f.why;
            tallied = false;
            if (f.lookup && !raise.lookup) raise = f;
        }
        readPattern_.clear();
        readingTag_.clear();
        // A pattern class the read was first to ask for keeps no arguments of the read's: the unit's first asker gives its own.
        for (std::size_t s = 0; s < readShallow_.size(); s++) {
            readIds_[readShallow_[s]] = ReadId{ readShallow_[s]->templateName(), readShallow_[s]->templateArgs() };     // for the class door
            readShallow_[s]->setSpecialization(std::string(), std::vector<TemplateArg>());
            readShallow_[s]->setTemplateNamespace(std::string());
        }
        readShallow_.clear();
        classDoor_ = p_.readLayout_ = false;
        p_.classStack_ = wasClasses;
        p_.currentClass_ = wasClass;
        p_.inlineOwner_ = wasInline;
        p_.classInstantiationTag_ = wasTag;
        p_.classInstantiationOf_ = wasOf;
        p_.instantiatingNamespace_ = wasNamespace;
        p_.instantiatingName_ = wasName;
        p_.instantiatingArgs_ = wasArgs;
        p_.instantiatingParams_ = wasParams;
        p_.instantiatingBinding_ = wasBinding;
        p_.instantiatingValues_ = wasValues;
        p_.heldForSpecialization_ = wasHeld;
        p_.deferSpecializationBodies_ = wasDeferring;
        p_.replayingInline_ = wasReplaying;
        p_.inTemplateArgs_ = wasInArgs;
        Type::nameDependentSizes(wasBody);
        p_.patternBody_ = wasBody;
        p_.patternUses_ = wasUses;
        unbindTemplateParameters(undo);
        p_.packs_ = wasPacks;
        p_.namespaceStack_ = wasStack;
        p_.restoreFunctionState(outer);
        p_.at_ = resume;
        p_.lookup_.popLayer(layer);
        specializations_.erase(specializations_.begin() + static_cast<long>(hadSpecializations), specializations_.end());
        p_.refTemps_ = hadTemps;
        memberTemplateMade_ = hadMemberTemplates;
        owedBodies_ = hadOwed;
        p_.syntaxTree_.kill(mark);
    }
    if (outermost && makeWanted()) {
        for (int d = 0; d < ReadDoors; d++) {
            declRead_[d].resize(hadRead[static_cast<std::size_t>(d)]);
            declTally_[d][0] = hadTally[static_cast<std::size_t>(d)];
            declUnread_[d] = hadUnread[static_cast<std::size_t>(d)];
        }
        p_.syntaxTree_.forget(hadNotes);
        defaultReport_ = hadDefaults, deducedDefaults_ = hadDeduced;     // a default the read tried, counted by the read made again
        for (std::map<std::string, long>::iterator f = fallbackCensus_.begin(); f != fallbackCensus_.end();)
            if (f->first.compare(0, 9, "default: ") != 0) ++f;
            else if (hadFallback.count(f->first) != 0) f->second = hadFallback.at(f->first), ++f;
            else fallbackCensus_.erase(f++);
        readDeclaration(decl, door, which);
        return;
    }
    const std::size_t at = door == ReadPartial ? decl.partials[which].bodyAt + readShift_ : door == ReadOutOfLine ? decl.outOfLine[which].start :
                           door == ReadAlias ? decl.aliasAt : decl.afterParams + readShift_;
    if (raise.lookup && arity_ == nullptr) {     // inside an outer read, that read's to raise; at top level the program's error; a length's read raises none
        readRaised_++;
        p_.src_.failLookup(raise.pos, raise.why + " (in the definition of the template '" + decl.name + "', [temp.res]/" +
                                      (raise.body ? "8)" : "10)"), true);
    }
    if (!tallied) tallyRead(door, mark, why, door != ReadAlias, at);
    if (door == ReadMember && (substitute_ || checkBodies_) && outermost && why.empty() && decl.classParams.empty() && decl.classBinding.empty() && !declRead_[ReadMember].empty())
        readBody_[at] = declRead_[ReadMember].back();
    // Under the check alone a class over a pack is read for each short length too, as the switch reads it at need (classArity).
    for (std::size_t n = 0; checkBodies_ && !substitute_ && outermost && arity_ == nullptr && why.empty() && (door == ReadClass || partial) && n < ownPackLengths; n++) {
        Packs lengths(params.size());
        for (std::size_t q = 0; q < params.size(); q++)
            if (params[q].isPack) lengths[q].resize(n);
        classArity(decl, partial, which, params, lengths);
    }
}

// A function template over a type pack, read again for the pack's length in `packs`: each member a parameter of its own
// (packMember), so its expansions are written out as the single pattern read cannot write them. Its census left as it was.
std::size_t Templates::readArity(const TemplateDecl &decl, const Packs &packs) {
    std::size_t pack = decl.params.size();
    for (std::size_t i = 0; i < decl.params.size(); i++)
        if (decl.params[i].isPack) {
            if (pack != decl.params.size() || decl.params[i].type != nullptr || decl.params[i].isTemplate || i >= packs.size()) return 0;
            pack = i;
        }
    if (pack == decl.params.size()) return 0;
    const std::size_t key = arityKey(decl.afterParams, packs[pack].size());
    if (readBody_.count(key) != 0) return key;
    if (!arityTried_.insert(key).second || p_.patternUses_) return 0;
    Packs members(decl.params.size());
    for (std::size_t m = 0; m < packs[pack].size(); m++) members[pack].push_back(p_.types_.packMember(static_cast<int>(pack), m));
    std::vector<std::vector<syntax::NodeId> > hadRead;
    std::vector<long> hadTally;
    std::vector<std::map<std::string, int> > hadUnread;
    for (int d = 0; d < ReadDoors; d++) {
        hadRead.push_back(declRead_[d]);
        hadTally.push_back(declTally_[d][0]);
        hadUnread.push_back(declUnread_[d]);
    }
    const std::pair<std::size_t, std::size_t> hadNotes = p_.syntaxTree_.noted();
    arity_ = &members, readShift_ = key - decl.afterParams;
    readDeclaration(decl, ReadFunction);
    arity_ = nullptr, readShift_ = 0;
    for (int d = 0; d < ReadDoors; d++) {
        declRead_[d] = hadRead[static_cast<std::size_t>(d)];
        declTally_[d][0] = hadTally[static_cast<std::size_t>(d)];
        declUnread_[d] = hadUnread[static_cast<std::size_t>(d)];
    }
    p_.syntaxTree_.forget(hadNotes);
    return readBody_.count(key) != 0 ? key : 0;
}

// R5-o: a class over one type pack whose held member bodies name it, read again for the pack's length in `packs`, as readArity
// reads a function's: its members' bodies at the key past the template's own, the pack's members packMember. Else 0.
std::size_t Templates::classArity(const TemplateDecl &decl, bool partial, std::size_t which, const std::vector<TemplateParam> &params, const Packs &packs) {
    std::size_t pack = params.size();
    for (std::size_t i = 0; i < params.size(); i++)
        if (params[i].isPack) {
            if (pack != params.size() || params[i].type != nullptr || params[i].isTemplate || i >= packs.size()) return 0;
            pack = i;
        }
    const std::size_t start = partial ? decl.partials[which].bodyAt : decl.afterParams;
    if (pack == params.size() || params[pack].name.empty() || p_.patternUses_ || readClass_.count(start) == 0) return 0;
    const std::size_t key = arityKey(start, packs[pack].size());
    if (readClass_.count(key) != 0) return key;
    if (!arityTried_.insert(key).second) return 0;
    Packs members(params.size());
    for (std::size_t m = 0; m < packs[pack].size(); m++) members[pack].push_back(p_.types_.packMember(static_cast<int>(pack), m));
    std::vector<std::vector<syntax::NodeId> > hadRead;
    std::vector<long> hadTally;
    std::vector<std::map<std::string, int> > hadUnread;
    for (int d = 0; d < ReadDoors; d++) {
        hadRead.push_back(declRead_[d]);
        hadTally.push_back(declTally_[d][0]);
        hadUnread.push_back(declUnread_[d]);
    }
    const std::pair<std::size_t, std::size_t> hadNotes = p_.syntaxTree_.noted();
    const Packs *const outerArity = arity_;
    const std::size_t outerShift = readShift_;
    arity_ = &members, readShift_ = key - start;
    readDeclaration(decl, partial ? ReadPartial : ReadClass, partial ? which : 0);
    arity_ = outerArity, readShift_ = outerShift;
    for (int d = 0; d < ReadDoors; d++) {
        declRead_[d] = hadRead[static_cast<std::size_t>(d)];
        declTally_[d][0] = hadTally[static_cast<std::size_t>(d)];
        declUnread_[d] = hadUnread[static_cast<std::size_t>(d)];
    }
    p_.syntaxTree_.forget(hadNotes);
    return readClass_.count(key) != 0 && readMembers_.count(key) != 0 ? key : 0;
}

// R5-o: the covered class `s` its member bodies are made under - with classArity's read of its pack's length standing last, the
// pack's members mapped, where its bodies name the pack and that read's members are the made class's; else `s` itself.
const Templates::Substituted &Templates::coveredFor(const Specialization &cls, const Substituted &s) {
    const std::map<std::string, Substituted>::const_iterator had = arityCovered_.find(cls.key);
    if (had != arityCovered_.end()) return had->second;
    const std::map<std::string, CoveredPick>::const_iterator pick = coveredPick_.find(cls.key);
    const std::map<std::string, TemplateDecl>::const_iterator decl = templates_.find(cls.name);
    const Type *made = s.to.empty() ? nullptr : s.to.back();
    std::size_t key = 0;
    if (pick != coveredPick_.end() && decl != templates_.end() && made != nullptr && substitute_)
        key = classArity(decl->second, pick->second.partial, pick->second.which, cls.params, cls.packs);
    Substituted &mine = arityCovered_[cls.key];
    mine = s;
    if (key == 0) return mine;
    Substituted bare = s;
    for (std::size_t q = 0; q < cls.params.size() && q < cls.packs.size(); q++)
        for (std::size_t m = 0; cls.params[q].isPack && m < cls.packs[q].size(); m++)
            bare.from.push_back(p_.types_.packMember(static_cast<int>(q), m)), bare.to.push_back(cls.packs[q][m]);
    std::map<std::string, std::string> symbols;
    if (classMembers(key, bare, made, cls.key, pick->second.fnFrom, &symbols, pick->second.fnTo) != "equal") return mine;
    readSymbol_.insert(symbols.begin(), symbols.end());
    readStands(key, made, &bare);
    bare.readShift = key - (pick->second.partial ? decl->second.partials[pick->second.which].bodyAt : decl->second.afterParams);
    mine = bare;
    return mine;
}

// Where a specialization's read is kept: its pack's length's (readArity), else the template's one read.
std::size_t Templates::readAt(const Specialization &sp) const {
    for (std::size_t q = 0; q < sp.params.size(); q++)
        if (sp.params[q].isPack && sp.params[q].type == nullptr && !sp.params[q].isTemplate && q < sp.packs.size())
            return arityKey(sp.start, sp.packs[q].size());
    return sp.start;
}

// The member templates registered under `tag` and defined in its class.
std::vector<TemplateDecl> Templates::memberTemplatesUnder(const std::string &tag) const {
    std::vector<TemplateDecl> mine;
    for (std::map<std::string, std::vector<TemplateDecl> >::const_iterator m = memberTemplates_.lower_bound(tag + "::");
         m != memberTemplates_.end() && m->first.compare(0, tag.size() + 2, tag + "::") == 0; ++m)
        for (std::size_t t = 0; t < m->second.size(); t++)
            if (m->second[t].defined && !m->second[t].outOfLineBody) mine.push_back(m->second[t]);
    return mine;
}

void Templates::readMemberTemplatesOf(const std::string &tag) {
    if (p_.patternUses_) return;
    const std::vector<TemplateDecl> mine = memberTemplatesUnder(tag);
    for (std::size_t t = 0; t < mine.size(); t++) {
        if (!mine[t].classParams.empty()) continue;
        readDeclaration(mine[t], ReadMember);
        const std::size_t pack = ownPack(mine[t]);
        for (std::size_t n = 0; (substitute_ || checkBodies_) && pack < mine[t].params.size() && n < ownPackLengths; n++) {
            Packs members(mine[t].params.size());
            for (std::size_t m = 0; m < n; m++) members[pack].push_back(p_.types_.packMember(static_cast<int>(pack), m));
            std::vector<std::vector<syntax::NodeId> > hadRead;
            std::vector<long> hadTally;
            std::vector<std::map<std::string, int> > hadUnread;
            for (int d = 0; d < ReadDoors; d++) {
                hadRead.push_back(declRead_[d]);
                hadTally.push_back(declTally_[d][0]);
                hadUnread.push_back(declUnread_[d]);
            }
            const std::pair<std::size_t, std::size_t> hadNotes = p_.syntaxTree_.noted();
            arity_ = &members, readShift_ = arityKey(mine[t].afterParams, n) - mine[t].afterParams;
            readDeclaration(mine[t], ReadMember);
            arity_ = nullptr, readShift_ = 0;
            for (int d = 0; d < ReadDoors; d++) {
                declRead_[d] = hadRead[static_cast<std::size_t>(d)];
                declTally_[d][0] = hadTally[static_cast<std::size_t>(d)];
                declUnread_[d] = hadUnread[static_cast<std::size_t>(d)];
            }
            p_.syntaxTree_.forget(hadNotes);
        }
    }
}

// `keep`: each body's read node and frame steps kept by its start, as a member's, for madeMemberTemplate.
void Templates::readMemberTemplates(const std::string &readTag, std::size_t outer, Program *pattern, bool keep) {
    const std::vector<TemplateDecl> mine = memberTemplatesUnder(readTag);
    for (std::size_t t = 0; t < mine.size(); t++) readMemberTemplateLengths(mine[t], outer, pattern, keep);
}

// One member template read under its class's read, and with `keep` once more for each of its own pack's short lengths.
void Templates::readMemberTemplateLengths(const TemplateDecl &mt, std::size_t outer, Program *pattern, bool keep) {
    readMemberTemplate(mt, outer, pattern, keep, nullptr, mt.afterParams);
    const std::size_t pack = ownPack(mt);
    for (std::size_t n = 0; keep && pack < mt.params.size() && n < ownPackLengths; n++) {
        Packs members(mt.params.size());
        for (std::size_t m = 0; m < n; m++) members[pack].push_back(p_.types_.packMember(static_cast<int>(outer + pack), m));
        std::vector<std::vector<syntax::NodeId> > hadRead;
        std::vector<long> hadTally;
        std::vector<std::map<std::string, int> > hadUnread;
        for (int d = 0; d < ReadDoors; d++) {
            hadRead.push_back(declRead_[d]);
            hadTally.push_back(declTally_[d][0]);
            hadUnread.push_back(declUnread_[d]);
        }
        const std::pair<std::size_t, std::size_t> hadNotes = p_.syntaxTree_.noted();
        readMemberTemplate(mt, outer, pattern, true, &members, arityKey(mt.afterParams, n));
        for (int d = 0; d < ReadDoors; d++) {
            declRead_[d] = hadRead[static_cast<std::size_t>(d)];
            declTally_[d][0] = hadTally[static_cast<std::size_t>(d)];
            declUnread_[d] = hadUnread[static_cast<std::size_t>(d)];
        }
        p_.syntaxTree_.forget(hadNotes);
    }
}

std::size_t Templates::ownPack(const TemplateDecl &mt) {
    std::size_t pack = mt.params.size();
    for (std::size_t i = 0; i < mt.params.size(); i++)
        if (mt.params[i].isPack) {
            if (pack != mt.params.size() || mt.params[i].type != nullptr || mt.params[i].isTemplate) return mt.params.size();
            pack = i;
        }
    return pack;
}

// One read of a member template's body under its class's read, its own parameters past the class's (`outer`); with `members`,
// its own pack's members packMember, kept at `key`.
void Templates::readMemberTemplate(const TemplateDecl &mt, std::size_t outer, Program *pattern, bool keep, const Packs *members, std::size_t key) {
    const std::size_t from = p_.syntaxTree_.size();
    const bool wasBody = p_.memberTemplateBody_;
    std::string refused;
    struct FramesBack { Parser *p; std::map<std::size_t, std::vector<FrameEvent> > *was; ~FramesBack() { p->bodyFrames_ = was; } } framesBack = { &p_, p_.bodyFrames_ };
    std::map<std::size_t, std::vector<FrameEvent> > shifted;
    if (keep && members != nullptr) { shifted[mt.afterParams]; p_.bodyFrames_ = &shifted; }
    else if (keep) { readFrames_[mt.afterParams].clear(); p_.bodyFrames_ = &readFrames_; }
    const std::size_t fnsHad = pattern->functions.size();
    const std::size_t readHad = declRead_[ReadMember].size();
    try {
        Parser::Trial one(&p_);
        std::vector<const Type *> binding;
        for (std::size_t i = 0; i < mt.params.size(); i++)
            binding.push_back(members != nullptr && mt.params[i].isPack ? nullptr : p_.types_.templateParam(static_cast<int>(outer + i)));
        const std::vector<long long> values(binding.size(), 0);
        const Packs packs = members != nullptr ? *members : Packs(mt.params.size());
        const std::vector<TemplateArg> args = argumentsFromBinding(mt.params, binding, values, packs);
        Parser::BoundParams bound(&p_);
        bindTemplateParameters(mt.params, binding, values, packs, &bound.undo);
        const std::string display = specializationKey(mt.isConstructor ? mt.ownerLocal : mt.name, args);
        replayMemberTemplate(mt, display, mt.ownerTag + "::" + display, args, nullptr, false);
        if (keep && pattern->functions.size() > fnsHad) keepRead(key, pattern->functions.back());
    } catch (const SubstitutionFailure &f) {
        refused = f.why;
    }
    p_.memberTemplateBody_ = wasBody;
    p_.current_ = pattern;
    if (keep && members != nullptr) readFrames_[key].swap(shifted[mt.afterParams]);
    tallyRead(ReadMember, from, refused, true, key);
    if (keep && declRead_[ReadMember].size() > readHad) readBody_[key] = declRead_[ReadMember].back();
}

void Templates::holdDeclarations() {
    if (!checkBodies_) return;
    for (int door = 0; door < ReadDoors; door++)
        for (std::size_t i = 0; i < declRead_[door].size(); i++) {
            const syntax::NodeId read = declRead_[door][i];
            declTally_[door][0]++;
            const std::map<std::uint32_t, syntax::NodeId>::const_iterator held = bodyOnce_.find(p_.syntaxTree_.node(read).loc);
            if (held == bodyOnce_.end()) declTally_[door][4]++;
            else {
                int d = p_.syntaxTree_.differs(held->second, read);
                // A type pack's pattern holds its expansions unwritten: the read for the replay's length (readArity) is the one made.
                if (d == 2 && door == ReadFunction) {
                    const syntax::NodeId arity = arityRead(read, held->second);
                    if (arity.valid()) d = p_.syntaxTree_.differs(held->second, arity);
                }
                if (d == 2 && door != ReadFunction) d = classArityDiffers(read, held->second);
                declTally_[door][1 + d]++;
                if (door == ReadFunction && d == 2 && declShapes_.insert(p_.syntaxTree_.node(read).loc).second)
                    declShapeTrees_.push_back("read " + p_.syntaxTree_.spelled(read) + "\n-check=templates declaration shape: replayed " + p_.syntaxTree_.spelled(held->second));
            }
        }
}

// A pack template's read for the length `replay` was made at, where `read` is its pattern: one function parameter pack
// written as the replay's members, the other parameters as they are. Invalid where the declaration is no such template.
syntax::NodeId Templates::arityRead(syntax::NodeId read, syntax::NodeId replay) {
    const syntax::Tree &st = p_.syntaxTree_;
    const auto vars = [&st](syntax::NodeId fn) {
        std::uint32_t n = 0;
        while (n < st.node(fn).count && st.node(st.child(fn, n)).kind == syntax::Kind::Var) n++;
        return n;
    };
    if (vars(replay) + 1 < vars(read)) return syntax::NodeId();
    for (std::map<std::string, std::vector<TemplateDecl> >::const_iterator t = fnTemplates_.begin(); t != fnTemplates_.end(); ++t)
        for (std::size_t k = 0; k < t->second.size(); k++) {
            const TemplateDecl &decl = t->second[k];
            if (!decl.signature.valid() || st.node(decl.signature).loc != st.node(read).loc) continue;
            Packs packs(decl.params.size());
            for (std::size_t q = 0; q < decl.params.size(); q++)
                if (decl.params[q].isPack) packs[q].resize(vars(replay) + 1 - vars(read));
            const std::map<std::size_t, syntax::NodeId>::const_iterator body = readBody_.find(readArity(decl, packs));
            return body != readBody_.end() && body->second.v != read.v ? body->second : syntax::NodeId();
        }
    return syntax::NodeId();
}

// R5-o: a member of a class over a pack, read again for each pack length (classArity) - the nearest of those reads to the replay.
int Templates::classArityDiffers(syntax::NodeId read, syntax::NodeId replay) const {
    int d = 2;
    for (std::map<std::size_t, syntax::NodeId>::const_iterator b = readBody_.begin(); b != readBody_.end(); ++b) {
        if (b->second.v != read.v || b->first >= arityApart) continue;
        for (std::map<std::size_t, syntax::NodeId>::const_iterator k = readBody_.lower_bound(b->first + arityApart);
             k != readBody_.end() && d != 0; k = readBody_.lower_bound((k->first / arityApart + 1) * arityApart + b->first))
            if (k->first % arityApart == b->first) d = std::min(d, p_.syntaxTree_.differs(replay, k->second));
    }
    return d;
}

std::string Templates::bodiesReport() const {
    std::string out = "-check=templates: bodies=" + std::to_string(bodyTally_[0] + bodyTally_[1] + bodyTally_[2] + bodyTally_[3]) +
                      " held=" + std::to_string(bodyTally_[0]) + " same=" + std::to_string(bodyTally_[1]) +
                      " text=" + std::to_string(bodyTally_[2]) + " shape=" + std::to_string(bodyTally_[3]) +
                      " declared=" + std::to_string(signatureTally_[0]) + " signature=" + std::to_string(signatureTally_[1]) + "\n";
    for (std::set<std::uint32_t>::const_iterator i = bodyShapes_.begin(); i != bodyShapes_.end(); ++i)
        out += "-check=templates shape: " + p_.src_.where(*i) + "\n";
    for (std::size_t i = 0; i < builtFailed_.size(); i++) out += "-check=templates failed: " + builtFailed_[i] + "\n";
    for (int door = 0; door < ReadDoors; door++) {
        long unread = 0;
        for (std::map<std::string, int>::const_iterator i = declUnread_[door].begin(); i != declUnread_[door].end(); ++i) unread += i->second;
        // A door the unit never came to prints nothing: the function door's lines are the record's.
        if (door != ReadFunction && declTally_[door][0] + unread == 0) continue;
        const std::string head = door == ReadFunction ? "" : std::string(" ") + readDoorNames[door];
        out += "-check=templates declarations" + (door == ReadFunction ? std::string(": functions=") : head + ": bodies=") +
               std::to_string(declTally_[door][0] + unread) + " read=" + std::to_string(declTally_[door][0]) +
               " unread=" + std::to_string(unread) + " same=" + std::to_string(declTally_[door][1]) + " text=" + std::to_string(declTally_[door][2]) +
               " shape=" + std::to_string(declTally_[door][3]) + " unreplayed=" + std::to_string(declTally_[door][4]) + "\n";
        if (door == ReadFunction) {
            for (std::set<std::uint32_t>::const_iterator i = declShapes_.begin(); i != declShapes_.end(); ++i)
                out += "-check=templates declaration shape: " + p_.src_.where(*i) + "\n";
            for (std::size_t i = 0; i < declShapeTrees_.size(); i++) out += "-check=templates declaration shape: " + declShapeTrees_[i] + "\n";
        }
        for (std::map<std::string, int>::const_iterator i = declUnread_[door].begin(); i != declUnread_[door].end(); ++i)
            out += "-check=templates unread" + head + " (" + std::to_string(i->second) + "): " + i->first + "\n";
    }
    if (readRaised_ > 0) out += "-check=templates read raised (" + std::to_string(readRaised_) + ")\n";
    for (std::map<std::string, int>::const_iterator i = substCensus_.begin(); i != substCensus_.end(); ++i)
        out += "-check=templates subst (" + std::to_string(i->second) + "): " + i->first + "\n";
    for (std::map<std::string, int>::const_iterator i = classCensus_.begin(); i != classCensus_.end(); ++i)
        out += "-check=templates class (" + std::to_string(i->second) + "): " + i->first + "\n";
    for (std::map<std::string, int>::const_iterator i = memberCensus_.begin(); i != memberCensus_.end(); ++i)
        out += "-check=templates member (" + std::to_string(i->second) + "): " + i->first + "\n";
    for (std::map<std::string, int>::const_iterator i = frameCensus_.begin(); i != frameCensus_.end(); ++i)
        out += "-check=templates frame (" + std::to_string(i->second) + "): " + i->first + "\n";
    for (std::map<std::string, int>::const_iterator i = shellCensus_.begin(); i != shellCensus_.end(); ++i)
        out += "-check=templates shell (" + std::to_string(i->second) + "): " + i->first + "\n";
    for (std::map<std::string, int>::const_iterator i = madeCensus_.begin(); i != madeCensus_.end(); ++i)
        out += "-check=templates made (" + std::to_string(i->second) + "): " + i->first + "\n";
    for (std::map<std::string, int>::const_iterator i = conditionalCensus_.begin(); i != conditionalCensus_.end(); ++i)
        out += "-check=templates conditional (" + std::to_string(i->second) + "): " + i->first + "\n";
    for (std::map<std::string, int>::const_iterator i = splitCensus_.begin(); i != splitCensus_.end(); ++i)
        out += "-check=templates split (" + std::to_string(i->second) + "): " + i->first + "\n";
    return out;
}

static const char *frameStepName(char kind) {
    switch (kind) {
    case 'z': return "the frame's start"; case 'p': return "a nested function's frame"; case 'q': return "the outer frame put back";
    case 'o': return "a synthesised frame"; case 'c': return "the frame it closed into"; case 'd': return "a local";
    case 's': return "a lambda's deducing read";
    case 'a': return "a slot no local names"; case 'f': return "a slot given back"; case 'S': case 'R': return "the sret slot";
    case 'V': return "the variadic save area"; case 'e': return "the frame's size"; case 'b': return "a block";
    case 'K': return "a return's slot"; case 'W': return "a block's cleanup slot";
    }
    return "a step the check does not know";
}

// The scalar or void a bound call returns by value, the value endFullExpression keeps for the read's dependent call (void: none); else null.
const Type *Templates::keptValue(syntax::NodeId e, const Bound &b) const {
    const syntax::Tree &st = p_.syntaxTree_;
    std::map<std::uint32_t, const Type *>::const_iterator m = b.members.find(e.v);
    if (m == b.members.end() && st.node(e).kind == syntax::Kind::Call && st.node(e).count != 0) m = b.members.find(st.child(e, 0).v);     // `throws.push_back(t)`
    const std::map<std::uint32_t, std::size_t>::const_iterator c = b.calls.find(e.v);
    const Type *t = m != b.members.end() && m->second != nullptr && m->second->isFunction() ? m->second->returns()
                  : c != b.calls.end() ? p_.lookup_.functions_[c->second].returns : nullptr;
    return t != nullptr && (t->isScalar() || t->isVoid()) ? t->unqualified() : nullptr;
}

// `arg` is an argument of a bound call whose callee takes it by reference, so the replay copies it into no slot.
bool Templates::boundByReference(syntax::NodeId arg, const Bound &b) const {
    const syntax::Tree &st = p_.syntaxTree_;
    for (const std::pair<const std::uint32_t, std::size_t> &c : b.calls) {
        const syntax::NodeId call(c.first);
        if (st.node(call).kind != syntax::Kind::Call) continue;
        for (std::uint32_t k = 1; k < st.node(call).count; k++)
            if (st.child(call, k).v == arg.v) {
                const std::vector<const Type *> &ps = p_.lookup_.functions_[c.second].params;
                return k - 1 < ps.size() && ps[k - 1]->isReference();
            }
    }
    return false;
}

// R5-m: past the replay's nested frames from `j` that the read has not (a constructor template's declaration read while its
// constructMember ranks, [temp.deduct]): only a run that closes and whose 'q' puts back `size`, the outer frame, is passed over.
static std::size_t pastNested(const std::vector<FrameEvent> &replay, std::size_t j, int size, int *passed) {
    while (j < replay.size() && replay[j].kind == 'p') {
        std::size_t e = j;
        int depth = 0;
        do depth += replay[e].kind == 'p' || replay[e].kind == 's' ? 1 : replay[e].kind == 'q' ? -1 : 0; while (++e < replay.size() && depth > 0);
        if (depth > 0 || replay[e - 1].offset != size) return j;     // unclosed or not put back: held step by step, apart by name
        j = e, ++*passed;
    }
    return j;
}

// A run of steps from a nested frame's start at `from` to past the 'q' that puts the outer frame back; the log's end where it never closes.
static std::size_t pastRun(const std::vector<FrameEvent> &log, std::size_t from) {
    int depth = 0;
    do depth += log[from].kind == 'p' || log[from].kind == 's' ? 1 : log[from].kind == 'q' ? -1 : 0; while (++from < log.size() && depth > 0);
    return from;
}

// R5 (m8r5e80): the parser's `held` (ParserTopLevel.cpp's parameter list) - a class whose copy is a call arrives by address.
const Type *Templates::paramHeld(const FrameEvent &r, const Type *t) const {
    if (r.kind != 'd' || !r.param || t == nullptr || t->isReference() || p_.dependentType(t) || !t->unqualified()->isStructOrUnion()) return t;
    return Abi::passedByAddress(*t, p_.target_) ? p_.types_.referenceTo(t) : t;
}

// **Slice 2c**: the frame the read's steps lay under `s` from `start`, the parser's frameAlign_ before it - held against the
// replay's step by step: kind, type (at Made, the kernel's answer a door got) and offset - and in `raised` the widest slot past
// the alignment it started at, outside a nested function: what allocateFrameSlot records. Only the check reads the replay's.
std::string Templates::layFrame(const std::vector<FrameEvent> &read, const std::vector<FrameEvent> &replay, const Substituted &s, int start, int *raised, std::vector<int> *laidOut,
                                const Bound *b) {
    struct Frame { int size, align; std::vector<Parser::FreeSlot> free; };
    Frame now = { 0, 16, std::vector<Parser::FreeSlot>() };
    int nested = 0, passed = 0;
    *raised = 0;
    apartAt_.clear();
    guardLaid_ = false;
    ownedPads_ = false;
    std::vector<std::set<int> > owned(1);     // by frame: the live locals of a dependent class the binding gives a destructor
    std::vector<char> tempOwed(1, 0);     // by frame: a 'T' temporary with a destructor laid, its block's pad slot not yet
    std::vector<char> tempPending(1, 0);     // m8r5e85: such a 'T' whose full expression has not ended: 'Y' owes its pad, 'X' none
    bool flushOwed = false;     // the last full expression ended held such a 'T': a return's value is kept past its destructors
    std::size_t guardSlotAt = static_cast<std::size_t>(-2);     // the read step whose 'H' last laid wrapCleanups' slot
    std::vector<Frame> saved;
    std::set<int> guardedBlocks;     // the read's block groups a 'G' laid a guard in
    std::map<int, const Type *> autos;     // m8r5k47: an `auto` local's class by its serial (autoFrameType), for its 'f'
    std::map<int, const Type *> ranged;     // a dependent range's ends by serial, for their 'f'
    std::vector<int> laid(read.size(), 0);
    std::map<int, std::uint32_t> chosenLocals;     // by serial: a class local built by a constructor the binding chose, not the read's own
    if (b != nullptr)
        for (const std::pair<const std::uint32_t, std::size_t> &c : b->calls)
            if (p_.syntaxTree_.node(syntax::NodeId(c.first)).kind == syntax::Kind::Var && p_.declaredLocals_.count(c.first) != 0 &&
                (p_.localBuilt_.count(c.first) == 0 || p_.localBuilt_.at(c.first).symbol != p_.lookup_.functions_[c.second].symbol))
                chosenLocals[p_.declaredLocals_.at(c.first).serial] = c.first;
    const bool held = !replay.empty() || read.empty();      // no replay: the frame laid, checked against nothing
    std::size_t k = 0, j = 0, castAt = static_cast<std::size_t>(-2);
    const Type *castOf = nullptr;     // the class a 'T' just laid, whose cast the read laid a slot for as well
    for (; k < read.size() && (!held || j < replay.size()); k++) {
        FrameEvent r = read[k];
        if (r.kind == 's') {     // a lambda's return deduced over a reading thrown away, frame and all
            if (held && replay[j].kind != 's') return "a lambda's deducing read, which the replay did not make here";
            k = pastRun(read, k) - 1;
            if (held) j = pastRun(replay, j);
            continue;
        }
        bool flagged = false;
        std::vector<const Type *> bound;     // a 'T' temporary's scalar prvalue arguments its constructor binds by reference
        if (r.kind == 'a' && castAt + 1 != k) castOf = nullptr;
        if (r.kind == 'a' && r.node != 0 && b != nullptr && r.argument) {     // a class argument the bound callee takes by reference
            if (boundByReference(syntax::NodeId(r.node), *b)) continue;
        } else if (r.kind == 'a' && r.node != 0 && b != nullptr) {     // a full expression's dependent value kept across its temporaries
            const Type *v = keptValue(syntax::NodeId(r.node), *b);
            if (v != nullptr && v->isVoid()) continue;
            if (v != nullptr) r.type = v;
        }
        if (r.kind == 'R') {     // a dependent class returned by value: the sret slot where the instance returns it indirectly, or no step
            const Type *u = substitute(s, r.type, At{ p_.at_ }).type;
            if ((u == nullptr || p_.dependentType(u)) && frameReturns_ != nullptr) u = frameReturns_;     // cx-m86g: the instance's own
            if (u == nullptr || p_.dependentType(u)) return "the return type: a type the binding does not carry";
            if (!u->isStructOrUnion() || !p_.abi_.returnsIndirectly(*u, p_.target_, r.align != 0)) continue;
            r.kind = 'S', r.type = nullptr;
        }
        if (r.kind == 'B') {     // `const V &r = V();`: the temporary the reference binds, where the binding makes V a class
            const Type *u = substitute(s, r.type, At{ p_.at_ }).type;
            if (u == nullptr || p_.dependentType(u)) return "a reference's temporary: a type the binding does not carry";
            if (!u->unqualified()->isStructOrUnion()) return "a reference bound to a value-initialised scalar: the replay's temporary";
            if (p_.destructorOf(u->unqualified()) != nullptr) return "a reference bound to a value-initialised class with a destructor: the replay's";
            r.kind = 'a', r.type = u->unqualified();
        }
        if (r.kind == 'D' && r.type == nullptr) {     // a read's `delete at.n_` typed void: heldDelete's pointer, where it has a destructor
            const Deleted *held = nullptr;
            for (std::map<std::uint32_t, Deleted>::const_iterator d = b != nullptr ? b->deletes.begin() : std::map<std::uint32_t, Deleted>::const_iterator();
                 b != nullptr && d != b->deletes.end() && held == nullptr; ++d)
                if (d->second.operand == static_cast<std::uint32_t>(r.serial)) held = &d->second;
            if (held == nullptr) return "a delete's held pointer: a member the read typed void";
            if (held->dtor.empty()) continue;
            r.kind = 'a', r.type = p_.types_.pointerTo(held->made);
        }
        if (r.kind == 'D') {     // a read's `delete p` of a dependent pointee: deleteExpression's held pointer where it binds to a destructor
            const Type *u = substitute(s, r.type, At{ p_.at_ }).type;
            if (p_.dependentType(u)) return "a delete's held pointer: a type the binding does not carry";
            if (!u->isPointer() || p_.destructorOf(u->pointee()) == nullptr) continue;
            r.kind = 'a', r.type = u;
        }
        if (r.kind == 'C') {     // a read's static_cast of a dependent pointer: downcastPointer's held pointer where it steps back
            const Type *to = need(s, r.type).type, *v = need(s, r.from).type;
            if (to == nullptr || p_.dependentType(to)) return "a cast's held pointer: a type the binding does not carry";
            bool viaVirtual = false;
            if (v == nullptr || p_.dependentType(v)) { if (to->pointee()->unqualified()->isStructOrUnion()) return "a cast's operand: a type the binding does not carry"; continue; }
            if (downcastBy(v, to, &viaVirtual) <= 0) continue;
            r.kind = 'a', r.type = p_.types_.pointerTo(p_.types_.get(Kind::Char));
        }
        if (r.kind == 'T') {     // a read's dependent-name call: the replay's temporary slot where the bound class names it a class
            const syntax::NodeId callee(static_cast<std::uint32_t>(r.serial));
            const Type *u = memberTypeCalled(callee, s);
            if (u == nullptr && b != nullptr && b->members.count(callee.v) != 0 && foundMembers(callee) &&     // R5: dependentMemberCall's
                (p_.syntaxTree_.node(callee).marks & syntax::DependentName) != 0)
                u = b->members.at(callee.v) != nullptr && b->members.at(callee.v)->isFunction() ? b->members.at(callee.v)->returns() : nullptr;
            bool resultOnly = false;     // a plain call's class result: its slot, no constructTemporary's guard flag
            const std::map<std::uint32_t, std::size_t>::const_iterator adl = u == nullptr && b != nullptr ? b->calls.find(callee.v) : std::map<std::uint32_t, std::size_t>::const_iterator();
            if (u == nullptr && b != nullptr && adl != b->calls.end() && b->members.count(callee.v) == 0 &&
                p_.lookup_.functions_[adl->second].returns->isStructOrUnion() && !p_.dependentType(p_.lookup_.functions_[adl->second].returns)) {
                bool byValue = false;
                for (const Type *q : p_.lookup_.functions_[adl->second].params) byValue = byValue || q->isStructOrUnion();
                if (!byValue) u = p_.lookup_.functions_[adl->second].returns, resultOnly = true;     // `const Control c = controlOf(e)`
            }
            const std::map<std::uint32_t, std::size_t>::const_iterator by = b != nullptr ? b->calls.find(callee.v) : std::map<std::uint32_t, std::size_t>::const_iterator();
            if (b != nullptr && by != b->calls.end() && (u == nullptr || !u->unqualified()->isStructOrUnion())) {     // R5 (m8r5e54): completeCall's
                const std::vector<const Type *> &ps = p_.lookup_.functions_[by->second].params;     // slot for each class copied by value,
                const syntax::NodeId call = callOf(callee, *b);     // or a `V()` bound by reference, in order
                for (std::size_t q = 0; q < ps.size(); q++)
                    if (ps[q]->isStructOrUnion()) bound.push_back(ps[q]);
                    else if (call.valid() && q + 1 < p_.syntaxTree_.node(call).count &&
                             valueInitBound(p_.syntaxTree_.child(call, static_cast<std::uint32_t>(q + 1)), ps[q])) {
                        if (p_.destructorOf(ps[q]->referent()->unqualified()) != nullptr) return "a `V()` argument with a destructor bound by reference: the replay's";
                        bound.push_back(ps[q]->referent()->unqualified());
                    }
            }
            const std::map<std::uint32_t, const Type *>::const_iterator own = ownLosers_.find(callee.v);
            if (own != ownLosers_.end() && b != nullptr && b->members.count(callee.v) != 0) {     // the own-class loser's slot, laid while
                r.kind = 'a', r.type = own->second, r.serial = 0, castOf = nullptr;     // the call is ranked: before its copies (`bound`)
            } else if (bound.empty() && (u == nullptr || !u->unqualified()->isStructOrUnion() || p_.dependentType(u))) {
                continue;
            } else if (!bound.empty()) {     // the first copy's slot here, the rest after it (`bound`)
                r.kind = 'a', r.type = bound.front(), r.serial = 0, castOf = nullptr;
                bound.erase(bound.begin());
            } else {
                r.kind = 'a', r.type = u->unqualified(), r.serial = 0;
                for (const std::vector<const Type *> &slots : valueInitArguments(callee, u->unqualified(), s, b)) {     // its `V()` arguments'
                    for (const Type *e : slots)     // temporaries, laid first: a constructor's defaults' before its own (defaultsOf)
                        if (e->isStructOrUnion() && p_.destructorOf(e) != nullptr) tempPending.back() = true;
                    for (const Type *e : slots) {
                        now.size = alignTo(now.size + e->size(p_.target_), objectAlign(e, p_.target_));
                        if (objectAlign(e, p_.target_) > now.align) { now.align = objectAlign(e, p_.target_); if (nested == 0) *raised = now.align; }
                        if (held) j = pastNested(replay, j, now.size, &passed);
                        while (held && j < replay.size() && (replay[j].kind == 'K' || replay[j].kind == 'W')) j++;
                        if (held && (j >= replay.size() || replay[j].kind != 'a' || replay[j].type != e || replay[j].offset != now.size))
                            return "a value-initialised argument's temporary: apart from the replay's";
                        if (held) j++;
                    }
                }
                flagged = p_.destructorOf(r.type) != nullptr;     // constructTemporary's guard flag follows its slot
                if (flagged && !inPlaceCallee(b, callee.v)) tempPending.back() = true;     // its full expression's 'Y' owes its block's pad
                if (resultOnly) flagged = false;
                castOf = r.type, castAt = k;
                if (b != nullptr)     // R5 (m8r5e42): the slots bindReference lays for its constructor's arguments, as completeCall lays them
                    for (const std::pair<const std::uint32_t, std::size_t> &c : b->calls)
                        if (p_.syntaxTree_.node(syntax::NodeId(c.first)).count != 0 && p_.syntaxTree_.child(syntax::NodeId(c.first), 0).v == callee.v &&
                            boundTemporary(c.second) == r.type) bound = prvaluesBound(syntax::NodeId(c.first), c.second, *b);
                if (bound.empty() && b != nullptr && by != b->calls.end() && (b->members.count(callee.v) != 0 ||     // dependentMemberCall's,
                                                                              p_.lookup_.functions_[by->second].owner == r.type->tag()))     // or its constructor's:
                    for (const Type *p : p_.lookup_.functions_[by->second].params)     // class prvalues by value, copied after its result
                        if (p->isStructOrUnion()) bound.push_back(p->unqualified());
            }
        }
        if (r.kind == 'a' && castOf != nullptr && castAt + 1 == k && substitute(s, r.type, At{ p_.at_ }).type == castOf) {
            laid[k] = laid[castAt];     // the injected name's cast, `Box(o)`: the read's own slot for it is the 'T' just laid
            continue;
        }
        if (r.kind == 'P') {     // a read's `return To(x)` over a dependent To: its temporary where the binding makes To a class, then its scalars bound by reference
            const syntax::NodeId cast(static_cast<std::uint32_t>(r.serial));
            const Type *u = classCastTarget(cast, s);
            const std::map<std::uint32_t, std::size_t>::const_iterator c = u != nullptr && b != nullptr ? b->calls.find(cast.v) : std::map<std::uint32_t, std::size_t>::const_iterator();
            const bool copied = u != nullptr && b != nullptr && b->plains.count(cast.v) != 0;     // `new T(C(v))`: C's temporary, v's bytes
            if (!copied && (u == nullptr || b == nullptr || c == b->calls.end() || returnedCasts_.count(cast.v) == 0)) continue;
            r.kind = 'a', r.type = u, r.serial = 0, castOf = nullptr;
            if (!copied) bound = prvaluesBound(cast, c->second, *b, 0);
        }
        if (r.kind == 'I') {     // a read's call of a dependent callee: completeCall's slot for each class copied by value, through a pointer or `*`
            const syntax::NodeId call(static_cast<std::uint32_t>(r.serial));
            const Type *f = b != nullptr ? pointerCallee(call, s) : nullptr;
            if (f != nullptr && f->returns()->isStructOrUnion()) bound.push_back(f->returns());
            for (std::size_t q = 0; f != nullptr && q < f->params().size(); q++)
                if (f->params()[q]->isStructOrUnion()) bound.push_back(f->params()[q]);
            const std::map<std::uint32_t, std::size_t>::const_iterator by = b != nullptr ? b->calls.find(call.v) : std::map<std::uint32_t, std::size_t>::const_iterator();
            if (f == nullptr && b != nullptr && by != b->calls.end() && p_.syntaxTree_.node(p_.syntaxTree_.child(call, 0)).kind != syntax::Kind::Name) {
                syntax::NodeId c = p_.syntaxTree_.child(call, 0);
                while (p_.syntaxTree_.node(c).kind == syntax::Kind::Paren && p_.syntaxTree_.node(c).count == 1) c = p_.syntaxTree_.child(c, 0);
                if (p_.syntaxTree_.node(c).kind == syntax::Kind::Unary && p_.syntaxTree_.text(c) == "*" &&
                    p_.lookup_.functions_[by->second].returns->isStructOrUnion()) bound.push_back(p_.lookup_.functions_[by->second].returns);
                for (const Type *q : p_.lookup_.functions_[by->second].params)     // a function object's call through `*`: its result, its classes by value
                    if (q->isStructOrUnion()) bound.push_back(q);
            }
            if (f == nullptr && b != nullptr && by != b->calls.end() && p_.syntaxTree_.node(p_.syntaxTree_.child(call, 0)).kind == syntax::Kind::Member)
                for (const Type *q : prvaluesBound(call, by->second, *b)) bound.push_back(q);     // `out.push_back(a[i]->f())`: each scalar prvalue a reference binds
            if (bound.empty()) continue;
            r.kind = 'a', r.type = bound.front(), r.serial = 0, castOf = nullptr;
            bound.erase(bound.begin());
        }
        if (r.kind == 'O') {     // a read's dependent binary operator: completeCall's result slot where the bound operator returns a class
            const std::map<std::uint32_t, std::size_t>::const_iterator c = b != nullptr ? b->calls.find(static_cast<std::uint32_t>(r.serial)) : std::map<std::uint32_t, std::size_t>::const_iterator();
            if (b == nullptr || c == b->calls.end() || !p_.lookup_.functions_[c->second].returns->isStructOrUnion()) continue;
            r.kind = 'a', r.type = p_.lookup_.functions_[c->second].returns->unqualified(), r.serial = 0, castOf = nullptr;
        }
        if (r.kind == 'M') {     // a read's `o.f()` over a dependent `o`: completeCall's result slot where the bound call returns a class
            const std::map<std::uint32_t, std::pair<std::size_t, const Type *> >::const_iterator cv =
                b != nullptr ? b->converts.find(static_cast<std::uint32_t>(r.serial)) : std::map<std::uint32_t, std::pair<std::size_t, const Type *> >::const_iterator();
            if (b != nullptr && cv != b->converts.end() && cv->second.second->params().size() == 2)     // m8r5e84: the return's converted
                bound.push_back(boundTemporary(cv->second.first));     // temporary (returnsConverted_'s), laid after the call's slot
            if (b == nullptr || b->members.count(static_cast<std::uint32_t>(r.serial)) == 0) continue;
            const Type *fn = b->members.at(static_cast<std::uint32_t>(r.serial));
            if (fn == nullptr || !fn->isFunction()) continue;
            const syntax::NodeId call(static_cast<std::uint32_t>(r.serial));
            std::vector<const Type *> slots;     // `t_.erase(const_iterator(at))`: its cast's temporary, before the result's (the 'I' lays the copy)
            for (std::size_t q = 0; q < fn->params().size() && q < p_.syntaxTree_.node(call).count; q++) {
                const Type *p = fn->params()[q];
                const syntax::NodeId a = p_.syntaxTree_.child(call, static_cast<std::uint32_t>(q));
                if (p->isStructOrUnion() && p_.syntaxTree_.node(a).kind == syntax::Kind::Cast && b->calls.count(a.v) != 0 &&
                    p_.lookup_.functions_[b->calls.at(a.v)].owner == p->unqualified()->tag()) slots.push_back(p->unqualified());
            }
            if (fn->returns()->isStructOrUnion()) slots.push_back(fn->returns());
            if (slots.empty()) continue;
            r.kind = 'a', r.type = slots.front(), r.serial = 0;
            bound.insert(bound.end(), slots.begin() + 1, slots.end());
        }
        if (r.kind == 'G') {     // step 31a: a read's `new (p) T(x)`: guardFlag's int where the bound constructor arms the guard
            const std::map<std::uint32_t, Deleted>::const_iterator g = b != nullptr ? b->deletes.find(static_cast<std::uint32_t>(r.serial)) : std::map<std::uint32_t, Deleted>::const_iterator();
            if (b == nullptr || g == b->deletes.end()) continue;
            std::vector<const Type *> slots;     // each class moved in by value: materialiseCopy's slot, then its guard flag
            const std::vector<const Type *> none, &defaults = g->second.defaulted != static_cast<std::size_t>(-1) ? defaultsRead_.at(g->second.defaulted).slots : none;
            for (std::size_t q = 0; q < defaults.size(); q++) {     // a value-initialised one's defaults: the temporary's, less its own slot and flag
                if (defaults[q] == g->second.made) { q += q + 1 < defaults.size() && p_.destructorOf(defaults[q]) != nullptr; continue; }
                slots.push_back(defaults[q]);
                if (defaults[q]->isStructOrUnion() && p_.destructorOf(defaults[q]) != nullptr) tempPending.back() = true;
            }
            const syntax::NodeId made(static_cast<std::uint32_t>(r.serial));
            for (std::uint32_t q = 0; q < p_.syntaxTree_.node(made).count; q++) {     // by argument: its converted temporary, then its copy
                const std::uint32_t at = p_.syntaxTree_.child(made, q).v;
                const std::map<std::uint32_t, std::pair<std::size_t, const Type *> >::const_iterator cv = b->converts.find(at);
                if (cv != b->converts.end() && cv->second.second->params().size() == 2) {
                    const Type *ct = cv->second.second->params()[0]->pointee()->unqualified();
                    slots.push_back(ct);
                    if (p_.destructorOf(ct) != nullptr) slots.push_back(p_.types_.intType()), tempPending.back() = true;
                }
                const Copies::const_iterator c = g->second.copies.find(at);
                if (c == g->second.copies.end()) continue;
                slots.push_back(c->second.second);
                if (p_.destructorOf(c->second.second) == nullptr) continue;
                slots.push_back(p_.types_.intType());
                if (!Abi::calleeDestroys(*c->second.second, p_.target_)) tempPending.back() = true;     // the Microsoft callee destroys it
            }
            if (g->second.guarded) slots.push_back(p_.types_.intType()), guardedBlocks.insert(r.block), guardLaid_ = true;
            if (slots.empty()) continue;
            r.kind = 'a', r.type = slots.front(), r.serial = 0, r.block = 0, castOf = nullptr;
            bound.assign(slots.begin() + 1, slots.end());
        }
        if (r.kind == 'Q') {     // a read's `: m()` of a dependent member: the temporaries of the defaults its bound default constructor takes
            const Type *u = substitute(s, r.type, At{ p_.at_ }).type;
            if (u == nullptr || p_.dependentType(u)) return "a value-initialised member: a type the binding does not carry";
            std::vector<const Type *> slots;
            if (!u->unqualified()->isStructOrUnion() || defaultedDefault(u->unqualified(), &slots) == nullptr || slots.empty()) continue;
            r.kind = 'a', r.type = slots.front(), r.serial = 0, r.block = 0, castOf = nullptr;
            bound.assign(slots.begin() + 1, slots.end());
        }
        if (r.kind == 'H') {     // its block's end: wrapCleanups' exception pointer, where a guard there was bound (wrapMsCleanups lays none)
            if (guardedBlocks.count(r.serial) == 0 || p_.target_.microsoftNames()) continue;
            r.kind = 'a', r.serial = 0, guardSlotAt = k;
        }
        if (r.kind == 'X' || r.kind == 'Y') {     // m8r5e85: a declaration's flush destroys its temporaries with no pad (the replay's)
            const std::map<std::uint32_t, Deleted>::const_iterator kept = r.kind == 'Y' && r.node != 0 && b != nullptr ? b->deletes.find(r.node) : std::map<std::uint32_t, Deleted>::const_iterator();
            const bool keeps = r.kind == 'Y' && r.node != 0 && b != nullptr && kept != b->deletes.end() && tempPending.back() &&
                               kept->second.defaulted != static_cast<std::size_t>(-1);     // endFullExpression's slot for the placement new's pointer
            if (r.kind == 'Y' && tempPending.back()) tempOwed.back() = true, ownedPads_ = ownedPads_ || saved.empty();
            flushOwed = r.kind == 'Y' && tempPending.back(), tempPending.back() = false;
            if (!keeps) continue;
            r.kind = 'a', r.type = p_.types_.pointerTo(kept->second.made), r.serial = 0, r.node = 0, castOf = nullptr;
        }
        if (r.kind == 'K') {     // R5-e: a return's value slot, kept across the destructors of such a local live here (alive_)
            const Type *u = substitute(s, r.type, At{ p_.at_ }).type;
            if ((owned.back().empty() && !flushOwed) || u == nullptr || u->isVoid()) continue;
            if (owned.back().empty() && u->isReference()) r.type = p_.types_.pointerTo(u->referent());     // kept across the temporaries' destructors
            r.kind = 'a';
        }
        if (r.kind == 'W') {     // R5-e: a block's end where it declared such a local: wrapCleanups' exception pointer (Itanium's)
            bool mine = false;
            for (const int o : owned.back()) mine = mine || o > r.serial;
            if (tempPending.back()) ownedPads_ = ownedPads_ || saved.empty();     // a 'T' no mark ended: owed, as before
            mine = mine || tempOwed.back() || tempPending.back(), tempOwed.back() = tempPending.back() = false;     // or a class temporary with a destructor in it
            if (!mine || p_.target_.microsoftNames() || guardSlotAt + 1 == k) continue;     // one slot: the 'H' just laid it
            r.kind = 'a', r.serial = 0;
        }
        if (held && r.kind != 'p') j = pastNested(replay, j, now.size, &passed);
        while (held && j < replay.size() && (replay[j].kind == 'K' || replay[j].kind == 'W')) j++;     // a replay's marks: its slots are laid
        if (held && j >= replay.size()) break;
        // The read's nested frame the replay has not (a declaration read while a constructor ranks): passed over, as pastNested passes the replay's.
        if (held && r.kind == 'p' && replay[j].kind != 'p') {
            k = pastRun(read, k) - 1;
            continue;
        }
        const FrameEvent &y = held ? replay[j++] : r;
        const std::string step = frameStepName(r.kind);
        if (held && r.kind != y.kind) {
            apartAt_ = "read step " + std::to_string(k) + "/" + std::to_string(read.size()) + ", replay " + std::to_string(j - 1) + "/" + std::to_string(replay.size()) + " on:";
            for (std::size_t q = 0; q < replay.size(); q++)
                apartAt_ += std::string(q + 1 == j ? " |" : " ") + replay[q].kind + "@" + std::to_string(replay[q].offset) + (replay[q].type != nullptr ? ":" + replay[q].type->describe() : "");
            apartAt_ += "; the read's:";
            for (std::size_t q = 0; q < read.size(); q++) apartAt_ += std::string(q == k ? " |" : " ") + read[q].kind + "@" + std::to_string(read[q].offset);
            return "the read's " + step + " where the replay has " + frameStepName(y.kind);
        }
        const Type *byValue = substitute(s, r.type, At{ p_.at_ }).type;
        const Type *t = byValue;
        if (t != nullptr && p_.dependentType(t) && r.kind == 'd' && autoFrameType(r, s) != nullptr) t = autos[r.serial] = autoFrameType(r, s);     // m8r5k47
        if (t != nullptr && p_.dependentType(t) && r.kind == 'f' && autos.count(r.serial) != 0) t = autos[r.serial];
        if (t != nullptr && p_.dependentType(t) && r.kind == 'd' && r.name.compare(0, 3, ".rr") == 0 && k + 1 < read.size() && read[k + 1].node != 0) {
            const Type *c = boundMemberRange(syntax::NodeId(read[k + 1].node), s);     // `for (x : o.m)`'s `.rr`, by its ends' range
            if (c != nullptr) t = ranged[r.serial] = p_.types_.pointerTo(c);
        }
        if (r.kind == 'd' && r.node != 0) {     // a dependent range's end: its class's iterator (rangeEnds)
            RangeMade m;
            if (!rangeEnds(syntax::NodeId(r.node), s, &m).empty()) return step + ": a range-based 'for''s end the binding does not type";
            t = ranged[r.serial] = m.iter;
        }
        if (r.kind == 'f' && ranged.count(r.serial) != 0) t = ranged[r.serial];
        t = paramHeld(r, t);
        if (held && t != y.type) {
            apartAt_ = "read step " + std::to_string(k) + " " + (t != nullptr ? t->describe() : std::string("untyped")) + ", replay " + std::to_string(j - 1) + " " +
                       (y.type != nullptr ? y.type->describe() : std::string("untyped")) + " on:";
            for (std::size_t q = j - 1; q < replay.size(); q++) apartAt_ += std::string(" ") + replay[q].kind + "@" + std::to_string(replay[q].offset);
            apartAt_ += "; the read's:";
            for (std::size_t q = 0; q < read.size(); q++) apartAt_ += std::string(" ") + read[q].kind + "@" + std::to_string(read[q].offset);
            return step + ": typed apart";
        }
        if (t != nullptr && p_.dependentType(t)) return step + ": a type the binding does not carry";
        const Type *stored = t != nullptr && t->isReference() ? p_.types_.pointerTo(t->referent()) : t;
        int at = 0;
        if (r.kind == 'd')
            for (std::size_t i = now.free.size(); i-- > 0 && at == 0;)
                if (now.free[i].stored == stored && now.free[i].align >= r.align) { at = now.free[i].offset; now.free.erase(now.free.begin() + static_cast<long>(i)); }
        if (r.kind == 'd' && at != 0) {
            // a slot a closed scope gave back, taken as Parser::declare takes it: its offset is held below
        } else if ((r.kind == 'd' && at == 0) || r.kind == 'a') {
            const int align = std::max(objectAlign(stored, p_.target_), r.align);
            now.size = alignTo(now.size + stored->size(p_.target_), align);
            at = now.size;
            if (align > now.align) { now.align = align; if (nested == 0) *raised = align; }
        } else if (r.kind == 'f') {
            // The local this scope gives back: its declaration in this frame, a nested function's steps passed over.
            std::size_t d = k;
            for (int depth = 0; d-- > 0;) {
                if (read[d].kind == 'q') depth++;
                else if ((read[d].kind == 'p' || read[d].kind == 's') && depth-- == 0) d = 0;
                else if (read[d].kind == 'd' && depth == 0 && read[d].serial == r.serial) break;
            }
            if (d >= k || read[d].kind != 'd' || read[d].serial != r.serial) return step + ": a local the read never declared";
            at = laid[d];
            if (at > 0) now.free.push_back(Parser::FreeSlot{ stored, at, objectAlign(stored, p_.target_) });
        } else if (r.kind == 'z' || r.kind == 'p' || r.kind == 'o') {
            at = r.kind == 'o' ? now.size : 0;
            if (r.kind != 'z') saved.push_back(now), owned.push_back(std::set<int>()), tempOwed.push_back(0), tempPending.push_back(0);
            now.size = 0;
            now.free.clear();
            // The parser resets frameAlign_ for a nested function alone; any other frame starts where the last one left it.
            if (r.kind == 'p') { now.align = 16; nested++; }
            if (held && r.kind == 'z' && y.align != start) return step + ": its alignment, which the replay found apart";
            if (r.kind == 'z') now.align = start;
        } else if (r.kind == 'q' || r.kind == 'c') {
            if (saved.empty()) return step + ": a frame put back that was never saved";
            const int align = now.align;
            now = saved.back();
            if (r.kind == 'q') nested--;
            else now.align = align;
            saved.pop_back();
            if (owned.size() > 1) owned.pop_back(), tempOwed.pop_back(), tempPending.pop_back();
            at = now.size;
        } else if (r.kind == 'S') {
            at = now.size = alignTo(now.size + 8, 8);
        } else if (r.kind == 'V') {
            at = now.size = alignTo(now.size, 16) + 176;
        } else if (r.kind == 'e') {
            at = alignTo(now.size, 16);
        } else if (r.kind == 'b') {
            if (held && r.block != y.block) return step + ": the block it opens in";     // its offset is where it opens
            at = r.offset;
        } else return step;
        // A parameter the Microsoft ABI's callee destroys is alive_ as such a local is.
        const bool calleeOwned = r.param && byValue != nullptr && Abi::calleeDestroys(*byValue, p_.target_);
        const Type *ownedType = calleeOwned ? byValue : t;     // an `auto` local's is the class it deduced
        if (r.kind == 'd' && (!r.param || calleeOwned) && t != nullptr && (t->isStructOrUnion() || calleeOwned) && p_.dependentType(r.type) &&
            p_.destructorOf(ownedType->unqualified()) != nullptr) owned.back().insert(r.serial), ownedPads_ = ownedPads_ || saved.empty();
        if (r.kind == 'f') owned.back().erase(r.serial);
        laid[k] = at;
        if (held && at != y.offset) return step + ": its offset";
        const std::map<int, std::uint32_t>::const_iterator local = r.kind == 'd' && !r.param ? chosenLocals.find(r.serial) : chosenLocals.end();
        if (local != chosenLocals.end() && p_.declaredLocals_.at(local->second).name == r.name)     // its constructor's scalar prvalues bound by reference
            bound = prvaluesBound(syntax::NodeId(local->second), b->calls.at(local->second), *b, 0);
        if (flagged) bound.insert(bound.begin(), p_.types_.intType());     // the guard flag first, then bindReference's temporaries
        for (std::size_t e = 0; e < bound.size(); e++) {
            now.size = alignTo(now.size + bound[e]->size(p_.target_), objectAlign(bound[e], p_.target_));
            if (objectAlign(bound[e], p_.target_) > now.align) { now.align = objectAlign(bound[e], p_.target_); if (nested == 0) *raised = now.align; }
            while (held && j < replay.size() && (replay[j].kind == 'K' || replay[j].kind == 'W')) j++;
            if (held && (j >= replay.size() || replay[j].kind != 'a' || replay[j].type != bound[e] || replay[j].offset != now.size))
                return flagged && e == 0 ? "a temporary's guard flag: apart from the replay's" : "a temporary's prvalue argument bound by reference: apart from the replay's";
            if (held) j++;
        }
    }
    while (held && j < replay.size() && (replay[j].kind == 'K' || replay[j].kind == 'W')) j++;
    if (held && k == read.size()) j = pastNested(replay, j, now.size, &passed);
    while (held && j < replay.size() && (replay[j].kind == 'K' || replay[j].kind == 'W')) j++;
    if (held && (k != read.size() || j != replay.size())) return "the read's " + std::to_string(read.size()) + " steps against the replay's " + std::to_string(replay.size());
    if (passed > 0) frameCensus_["passed over: a replay's nested frame, closed, the outer frame put back at its size"] += passed;
    *laidOut = laid;
    return std::string();
}

// The census's name for a body whose frame is apart: its place, its symbol, and the read function's marks.
std::string Templates::placeAt(std::size_t start) const { return p_.src_.where(p_.tokens_[start % arityApart].pos) + ": "; }

std::string Templates::bodyNamed(std::size_t start, const std::string &symbol) const {
    const std::map<std::size_t, std::size_t>::const_iterator f = readFnAt_.find(start);
    const Function *g = f != readFnAt_.end() ? &readFns_[f->second] : nullptr;
    return "at " + p_.src_.where(p_.tokens_[start % arityApart].pos) + " " + symbol + (g == nullptr ? " (no read)" : g->isNoexcept() ? " (noexcept" : " (") +
           (g != nullptr && g->hasLandingPads() ? " pads" : "") + (throwsBefore_.count(start) ? " throwsBefore" : "") + (g != nullptr ? ")" : "") +
           " mayThrow=" + std::to_string(p_.mayThrow_) + ": " + apartAt_;
}

// Step 2's end: the function a read made at its declaration, kept by `at` beside its steps - its records, no body.
void Templates::keepRead(std::size_t at, const Function &f) {
    readFnAt_[at] = readFns_.size();
    readFns_.push_back(Function(f.name(), f.returns(), f.params(), p_.oneStatement({}), f.frameSize(), f.isStatic(), f.sretSlot(),
                                f.isVariadic(), f.regSaveSlot(), f.pos()));
    Function &g = readFns_.back();
    g.setHasThis(f.hasThis()); g.setHasLandingPads(f.hasLandingPads()); g.setNoexcept(f.isNoexcept()); g.setExceptionSpec(f.exceptionSpec());
    if (p_.lastDefinedSpec_) specRead_.insert(at);
    else specRead_.erase(at);
}

// cx-m86f: what the class door's read added to the lookup tables since `base`, each index kept from its table's start.
void Templates::keepEntries(std::size_t key, const TableSizes &base) {
    const Lookup &l = p_.lookup_;
    ReadEntries &e = readEntries_[key];
    e = ReadEntries();
    e.functions.assign(l.functions_.begin() + static_cast<long>(base.functions), l.functions_.end());
    e.globals.assign(l.globals_.begin() + static_cast<long>(base.globals), l.globals_.end());
    e.typedefs.assign(l.typedefs_.begin() + static_cast<long>(base.typedefs), l.typedefs_.end());
    e.enums.assign(l.enums_.begin() + static_cast<long>(base.enums), l.enums_.end());
    for (const std::pair<const std::string, std::vector<std::size_t> > &k : l.functionIndex_) {
        std::vector<std::size_t> mine;
        for (const std::size_t i : k.second)
            if (i >= base.functions) mine.push_back(i - base.functions);
        if (!mine.empty()) e.fnKeys.push_back(std::make_pair(k.first, mine));
    }
    for (const std::pair<const std::string, std::size_t> &k : l.globalIndex_)
        if (k.second >= base.globals) e.globalKeys.push_back(std::make_pair(k.first, k.second - base.globals));
    for (const std::pair<const std::string, std::size_t> &k : l.typedefIndex_)
        if (k.second >= base.typedefs) e.typedefKeys.push_back(std::make_pair(k.first, k.second - base.typedefs));
    for (const std::pair<const std::string, std::size_t> &k : l.enumIndex_)
        if (k.second >= base.enums) e.enumKeys.push_back(std::make_pair(k.first, k.second - base.enums));
}

// The entries kept, appended to the tables as they stand now; the layer they go into takes them back.
void Templates::putEntries(const ReadEntries &e) {
    Lookup &l = p_.lookup_;
    const TableSizes at = l.tableSizes();
    l.functions_.insert(l.functions_.end(), e.functions.begin(), e.functions.end());
    l.globals_.insert(l.globals_.end(), e.globals.begin(), e.globals.end());
    l.typedefs_.insert(l.typedefs_.end(), e.typedefs.begin(), e.typedefs.end());
    l.enums_.insert(l.enums_.end(), e.enums.begin(), e.enums.end());
    for (const std::pair<std::string, std::vector<std::size_t> > &k : e.fnKeys)
        for (const std::size_t i : k.second) l.functionIndex_[k.first].push_back(at.functions + i);
    for (const std::pair<std::string, std::size_t> &k : e.globalKeys) l.globalIndex_[k.first] = at.globals + k.second;
    for (const std::pair<std::string, std::size_t> &k : e.typedefKeys) l.typedefIndex_[k.first] = at.typedefs + k.second;
    for (const std::pair<std::string, std::size_t> &k : e.enumKeys) l.enumIndex_[k.first] = at.enums + k.second;
}

// The made class's overload an out-of-line member read at `start` defines: the read's member under the covered map, by symbol.
std::size_t Templates::outOfLineWhich(const Specialization &sp, std::size_t start, const std::string &tag, const std::string &key) {
    const std::map<std::size_t, std::string>::const_iterator read = readOutSymbol_.find(start);
    const std::map<std::string, Substituted>::const_iterator c = coveredClass_.find(sp.key);
    const std::map<std::string, TemplateDecl>::const_iterator decl = templates_.find(sp.name);
    const std::vector<std::size_t> *overloads = p_.lookup_.overloadsOf(key);
    if (!substitute_ || read == readOutSymbol_.end() || c == coveredClass_.end() || decl == templates_.end() || overloads == nullptr || tag != sp.key)
        return PendingBody::npos();
    const std::map<std::size_t, std::pair<std::string, std::vector<Signature> > >::const_iterator r = readMembers_.find(decl->second.afterParams);
    const Substituted &s = coveredFor(sp, c->second);
    if (r == readMembers_.end() || s.readShift != 0) return PendingBody::npos();
    for (const Signature &a : r->second.second) {
        if (a.symbol != read->second) continue;
        const std::string symbol = memberSymbol(a, memberName(a, r->second.first, tag, s), s, tag);
        for (const std::size_t f : *overloads)
            if (p_.lookup_.functions_[f].symbol == symbol) return f;
    }
    return PendingBody::npos();
}

// Slice 3b: a covered member body's frame laid from its read's steps, and the shell made from them, held against the replay's.
void Templates::memberFrame(const PendingBody &body, const Substituted &given, const std::vector<FrameEvent> &replayed) {
    struct ShiftBack { std::size_t *at, was; ~ShiftBack() { *at = was; } } shiftBack = { &memberShift_, memberShift_ };
    memberShift_ = given.readShift;
    const Parser::MadeBuilding building(p_);     // what membersBuilt notes, a base's constructor, madeMember notes as well
    Built reads;     // the read's members' constructors against the replay's: apart fails the unit by name
    std::vector<std::string> guards, pads;     // and its guarded members' slots and pads against the replay's
    const std::string symbol = p_.lookup_.functions_[body.which].symbol;
    const std::map<std::string, Bound>::const_iterator b = bound_.find(symbol);
    const Substituted &s = b != bound_.end() ? b->second.s : given;     // with the local classes and closures its shape made (madeMember's)
    const std::string stops = membersBuilt(body, symbol, &reads, &guards, s, &pads);
    const std::string built = stops.empty() ? builtApart(symbol, reads) : std::string();
    const std::string where = p_.src_.where(p_.tokens_[body.start].pos);
    if (!built.empty()) builtFailed_.push_back(where + ": " + built);
    std::size_t root = p_.definedBodies_.size();
    while (root-- > 0 && !(p_.syntaxFunctions_.count(p_.definedBodies_[root].v) && p_.syntaxFunctions_.at(p_.definedBodies_[root].v) == symbol)) {}
    constantsHeld(symbol, root < p_.definedBodies_.size() ? p_.definedBodies_[root] : syntax::NodeId(), readOf(body));
    // Where membersBuilt stopped, the body replays and its read is only held: with every guard's slot the replay lays.
    const std::size_t owed = guardsOwed(body, s);
    std::vector<FrameEvent> read = guardedFrame(readFrames_[readOf(body)], stops.empty() ? guards.size() : owed);
    if (read.empty() || replayed.empty()) { frameCensus_["member: no steps logged"]++; return; }
    if (stops.empty() && owed != guards.size()) frameCensus_["member: a guard membersBuilt did not ask (its list empty, a base's)"]++;
    if (wrapInherited(body)) { frameCensus_["member: replayed: a noexcept body wrapped by the calls of the bodies before it"]++; return; }
    int raised = 0;
    std::vector<int> laid;
    const bool throws = b != bound_.end() && b->second.throws;     // m8r5e11: laid alone first, for its pads, then with the wrap's slot
    if (throws && layFrame(read, std::vector<FrameEvent>(), s, replayed.front().kind == 'z' ? replayed.front().align : 0, &raised, &laid,
                           &b->second).empty() && throwsWrapped(b->second, readOf(body), (stops.empty() ? guards.size() : owed) != 0))
        read = guardedFrame(read, 1);
    laid.clear();
    const std::string apart = layFrame(read, replayed, s, replayed.front().kind == 'z' ? replayed.front().align : 0, &raised, &laid,
                                       b != bound_.end() ? &b->second : nullptr);
    frameCensus_[apart.empty() ? "member: equal" : "member: differ: " + apart + " - " + where + (apart.find("nested") == std::string::npos ? "" : " @ " + symbol)]++;
    if (!apart.empty()) frameCensus_["member " + bodyNamed(readOf(body), symbol) + " (guards " + std::to_string(guards.size()) + ")"]++;
    const std::string place = where + ": ";     // a guarded member's frame or pads apart fail it
    if (!apart.empty() && stops.empty() && !guards.empty()) builtFailed_.push_back(place + "a guarded member's frame apart: " + apart);
    if (!apart.empty()) return;
    Specialization sp;
    sp.start = readOf(body);
    sp.symbol = p_.lookup_.functions_[body.which].symbol;
    const std::vector<Function> &made = p_.current_->functions;
    std::size_t at = made.size();
    while (at-- > 0 && made[at].symbol() != sp.symbol) {}
    if (at >= made.size()) { shellCensus_["member: no function made"]++; return; }
    std::vector<Function> own;
    const std::string fromRead = madeFromRead(sp, s, read, laid, &own);
    memberNamed(body, &own.back());
    if (owed != 0) own.back().setHasLandingPads(true);     // every guard the replay's assemble lays, where membersBuilt stopped too
    if (guardLaid_) own.back().setHasLandingPads(true);    // step 31b: a guarded placement new's newStorage cleanup region
    if (throws && throwsWrapped(b->second, readOf(body), (stops.empty() ? guards.size() : owed) != 0)) own.back().setHasLandingPads(true);
    const std::string shell = shellApart(own.back(), made[at]);
    shellCensus_[shell.empty() ? "member: equal" : "member: differ: " + shell]++;
    const std::string side = !shell.empty() ? "its shell" : !fromRead.empty() ? "replayed: " + fromRead : madeApart(own.back(), made[at]);
    if (side.empty() && stops.empty() && membersSeen_ != nullptr) {     // madeMember's: what it notes by name beside the made body's uses
        std::vector<std::string> chosen(guards.begin(), guards.end());
        chosen.insert(chosen.end(), pads.begin(), pads.end());
        for (std::size_t q = 0; q < reads.size(); q++) chosen.push_back(reads[q].second.symbol);
        usesApart(symbol, *membersSeen_, place, "member: ", chosen);
    }
    madeCensus_[side.empty() ? "member: equal" : "member: differ: " + side]++;
    if (side == "its landing pads" && stops.empty() && !guards.empty()) builtFailed_.push_back(place + "a guarded member's landing pads apart");
}

// **Step 2's shell**: a Function's records, made from the read's steps as laid - a parameter's and a
// local's from its `d` (name, stored type, offset, scope, alignment, serial), the sret slot, the save area and the frame's size -
// and the rest from the function the read made at its declaration, as the replay's definition path sets it for a free function.
std::string Templates::madeFromRead(const Specialization &sp, const Substituted &s, const std::vector<FrameEvent> &read, const std::vector<int> &laid, std::vector<Function> *out) {
    std::vector<Param> params;
    std::vector< ::Local> locals;
    std::vector<int> blocks(1, 0);      // the block table -g reads, from topLevel's outermost block as enterBlock adds to it
    std::vector<std::size_t> opens;
    int depth = 0, size = 0, sret = 0, save = 0;
    for (std::size_t k = 0; k < read.size() && k < laid.size(); k++) {
        const FrameEvent &r = read[k];
        if (r.kind == 'p' || r.kind == 'o' || r.kind == 's') depth++;
        else if (r.kind == 'q' || r.kind == 'c') depth--;
        if (depth != 0) continue;
        if (r.kind == 'b') { blocks.push_back(r.block); opens.resize(blocks.size(), 0); opens.back() = static_cast<std::size_t>(laid[k]); }
        if (r.kind == 'S' || (r.kind == 'R' && laid[k] != 0)) sret = laid[k];
        else if (r.kind == 'V') save = laid[k];
        else if (r.kind == 'e') size = laid[k];
        if (r.kind != 'd') continue;
        const Type *t = substitute(s, r.type, At{ p_.at_ }).type;
        if (p_.dependentType(t) && autoFrameType(r, s) != nullptr) t = autoFrameType(r, s);     // m8r5k47: layFrame's
        RangeMade m;
        if (r.node != 0 && rangeEnds(syntax::NodeId(r.node), s, &m).empty()) t = m.iter;     // a dependent range's end, as layFrame's
        t = paramHeld(r, t);
        const Type *stored = t->isReference() ? p_.types_.pointerTo(t->referent()) : t;
        // A member's `this` is declared after its parameters and is its first (definition's paramSlots).
        if (r.param) params.insert(r.name == "this" ? params.begin() : params.end(), Param{ stored, laid[k] });
        locals.push_back(::Local(r.name, stored, laid[k], r.param, std::string(), r.block));
        locals.back().align = std::max(r.align, objectAlign(stored, p_.target_));
        locals.back().serial = r.serial;
        if (t->isReference()) locals.back().declared = t;
    }
    const std::map<std::size_t, std::size_t>::const_iterator at = readFnAt_.find(readAt(sp));
    const Function *f = at != readFnAt_.end() ? &readFns_[at->second] : nullptr;
    // A reference return is emitted as a pointer (emittedReturn): substituted as written, so `T &&` or `T` with T = U & is U *.
    const std::map<std::size_t, syntax::NodeId>::const_iterator body = readBody_.find(readAt(sp));
    const std::unordered_map<std::uint32_t, const Type *>::const_iterator written =
        body != readBody_.end() ? p_.declaredReturns_.find(body->second.v) : p_.declaredReturns_.end();
    const Type *as = written != p_.declaredReturns_.end() && written->second != nullptr ? substitute(s, written->second, At{ p_.at_ }).type
                   : f != nullptr ? substitute(s, f->returns(), At{ p_.at_ }).type : nullptr;
    const Type *const leaf = f != nullptr ? returnLeaf(f->returns()) : nullptr;
    const bool decl = leaf != nullptr && leaf->dependentExpr() != nullptr;
    const Type *const instance = decl || as == nullptr || p_.dependentType(as) ? instanceReturns(sp.symbol) : nullptr;     // Typer's too
    if (instance != nullptr) as = instance;     // cx-m86h: what the frame's 'R' takes - `enable_if<..>::type`, a decltype
    const Type *returns = as != nullptr && as->isReference() ? p_.types_.pointerTo(as->referent()) : as;
    // A covered class's constructor or destructor is named by its class: the program's, which the read class stands for.
    std::string name = f != nullptr ? f->name() : std::string();
    const bool cls = !s.from.empty() && s.from.back()->isStructOrUnion() && s.to.back()->isStructOrUnion();
    if (cls && (name == s.from.back()->tag() || name == "~" + s.from.back()->tag())) name = (name[0] == '~' ? "~" : "") + s.to.back()->tag();
    // R5 (m8r5e43, m8r5e50, m8r5e53): internal as its declaration's own namespace says - not the stack where it is made
    const std::map<std::string, TemplateDecl>::const_iterator own = templates_.find(sp.name);
    const bool internal = f != nullptr && (f->isStatic() || (own != templates_.end() && own->second.ns.find("_GLOBAL__N_1") != std::string::npos));
    out->push_back(Function(name, returns, params, p_.oneStatement({}), size, internal, sret,
                            f != nullptr && f->isVariadic(), save, f != nullptr ? f->pos() : 0, locals));
    Function &g = out->back();
    g.setBlocks(blocks, opens);
    g.setSymbol(sp.symbol);
    if (f == nullptr) return "no function read";
    if (decl && instance == nullptr) return "a decltype return, which the replay works out";
    if (returns == nullptr || p_.dependentType(returns)) return "a return type the binding does not carry";
    // Step 33: the read's exception marks, carried - the lowering lays the pads and regions from the typed tree, as for the replay's;
    // not past a parameter the read left dependent, nor an array (the replay's vector helper, `__cxx1_vec_del_`)
    if (!f->exceptionSpec().empty() || specRead_.count(sp.start) != 0) return "a dynamic exception specification, whose wrap the replay lays";
    const bool pads = f->hasLandingPads() || ownedPads_;     // R5-e: the read's T laid none; the bound class's destructor does
    if (f->isNoexcept() || pads) {
        for (const Param &q : f->params()) {
            const Type *t = returnLeaf(q.type);
            if (t != nullptr && t->dependentExpr() != nullptr) return "landing pads beside a decltype parameter, which the replay works out";
        }
        if (dependentCallee(s, sp.symbol, body != readBody_.end() ? body->second : syntax::NodeId()))
            return "landing pads beside a call whose read parameter stays a decltype, which the replay resolves";
        for (const ::Local &l : locals)
            if (l.type->isArray()) return "landing pads beside an array, whose vector helper the replay emits";
    }
    g.setNoexcept(f->isNoexcept()); g.setExceptionSpec(f->exceptionSpec()); g.setHasLandingPads(pads);
    if (!sp.display.empty() && f->name() == sp.name) g.setDisplayName(Type::displaySpelling(sp.display));
    g.setHasThis(f->hasThis());
    g.setInline(!internal);       // an instantiation replays inline: vague linkage unless internal
    return std::string();
}

// A call in the read body the binding chose no callee for, its read function type's parameter still a decltype under the
// binding: the lowering's argument list refuses it (classref's `Key local(k.k + 1)`, read as `Key(decltype(k.k + 1))`).
bool Templates::dependentCallee(const Substituted &s, const std::string &symbol, syntax::NodeId fn) const {
    if (!fn.valid()) return false;
    const syntax::Tree &st = p_.syntaxTree_;
    const std::map<std::string, Bound>::const_iterator b = bound_.find(symbol);
    std::vector<syntax::NodeId> todo(1, fn);
    while (!todo.empty()) {
        const syntax::NodeId id = todo.back();
        todo.pop_back();
        for (std::uint32_t i = 0; i < st.node(id).count; i++) todo.push_back(st.child(id, i));
        const auto l = p_.localBuilt_.find(id.v);     // a local's constructor, which Typer::localBuilt hands on unbound
        const bool chosen = b != bound_.end() && (b->second.calls.count(id.v) != 0 || b->second.plains.count(id.v) != 0);     // R5-e's ownedLocal: bound
        if (!chosen && l != p_.localBuilt_.end() && l->second.signature != nullptr && l->second.signature->isFunction())
            for (const Type *q : l->second.signature->params())
                if (returnLeaf(q) != nullptr && returnLeaf(q)->dependentExpr() != nullptr) return true;
        const auto r = p_.resolutions_.find(id.v);
        if (r == p_.resolutions_.end() || r->second.type == nullptr || chosen) continue;
        const Type *ft = substitute(s, r->second.type, Keyed).type;
        if (ft == nullptr || !ft->isFunction()) continue;
        for (const Type *q : ft->params()) {
            const Type *leaf = returnLeaf(q);
            if (leaf != nullptr && leaf->dependentExpr() != nullptr) return true;
        }
    }
    return false;
}

// The shell made from the read held against the replay's function, record for record; serials one for one.
std::string Templates::shellApart(const Function &g, const Function &f) const {
    const std::vector<Param> &params = g.params();
    const std::vector< ::Local> &locals = g.locals();
    if (params.size() != f.params().size()) return "its parameters' count";
    for (std::size_t q = 0; q < params.size(); q++)
        if (params[q].type != f.params()[q].type || params[q].offset != f.params()[q].offset) return "a parameter";
    if (locals.size() != f.locals().size()) return "its locals' count";
    std::map<int, int> serials, back;      // the read numbers its locals as its own; the replay's, one for one
    // a range-for's own variables (`.rr6`) and a braced list's (`$list5`): named by the parser's count, the read's and the replay's apart
    const auto named = [](const std::string &n) {
        return n.empty() || (n[0] != '.' && n.compare(0, 5, "$list") != 0) ? n : n.substr(0, n.find_last_not_of("0123456789") + 1);
    };
    for (std::size_t q = 0; q < locals.size(); q++) {
        const std::vector< ::Local> &a = locals, &b = f.locals();
        if (named(a[q].name) != named(b[q].name) || a[q].type != b[q].type || a[q].offset != b[q].offset || a[q].isParam != b[q].isParam ||
            a[q].staticName != b[q].staticName) return "a local";
        if (a[q].scope != b[q].scope) return "a local's block";
        if (a[q].align != b[q].align || a[q].declared != b[q].declared) return "a local's alignment or declared type";
        if (!serials.insert(std::make_pair(b[q].serial, a[q].serial)).second || !back.insert(std::make_pair(a[q].serial, b[q].serial)).second)
            return "a local's serial, not one for one with the replay's";
    }
    if (g.sretSlot() != f.sretSlot() || g.regSaveSlot() != f.regSaveSlot()) return "the sret slot or the save area";
    if (g.frameSize() != f.frameSize()) return "the frame's size";
    if (g.blocks() != f.blocks() || g.blockPositions() != f.blockPositions()) return "the block table";
    return std::string();
}

// Step 2's end: the rest of what the replay's definition path sets on the function, held against the one made from the read.
std::string Templates::madeApart(const Function &g, const Function &f) const {
    if (g.name() != f.name()) return "its name";
    if (g.symbol() != f.symbol() || g.alias() != f.alias()) return "its symbol or alias";
    if (g.returns() != f.returns()) return "its return type";
    if (g.isStatic() != f.isStatic() || g.isInline() != f.isInline()) return "its linkage";
    if (g.isVariadic() != f.isVariadic() || g.pos() != f.pos() || g.hasThis() != f.hasThis()) return "its signature's marks";
    if (g.hasDisplayName() != f.hasDisplayName() || g.displayName() != f.displayName()) return "its display name";
    if (g.hasLandingPads() != f.hasLandingPads()) return "its landing pads";
    if (g.isNoexcept() != f.isNoexcept() || g.exceptionSpec() != f.exceptionSpec()) return "its exception specification";
    if (!f.synthesised().empty()) return "a synthesised function";
    return std::string();
}

// What a node folds to on the typed tree (Typer::typeNode): a sizeof's or a case's value, an enumerator's or a folded static
// member's - under a binding, 2f's value first - and an array local's bound; `has` false where the node carries none.
long long Templates::constantOf(const Bound *b, syntax::NodeId id, bool *has) const {
    const Parser &p = p_;
    *has = true;
    if (b != nullptr && b->values.count(id.v) != 0) return static_cast<long long>(b->values.at(id.v)) - 2147483648LL;
    if (b != nullptr && sizedUnder(b->s, id) != nullptr) return sizedUnder(b->s, id)->size(p.target_);     // R5-l: Typer::record's fold
    const auto vc = b != nullptr && p.syntaxTree_.node(id).count == 0 ? p.castTypes_.find(id.v) : p.castTypes_.end();
    if (vc != p.castTypes_.end() && vc->second != nullptr && valueInitScalar(id, substitute(b->s, vc->second, Keyed).type) != nullptr) return 0;     // R5-b: `T()`
    const auto k = p.keywordValues_.find(id.v);
    if (k != p.keywordValues_.end()) return k->second.first;
    const auto c = p.caseFacts_.find(id.v);
    if (c != p.caseFacts_.end() && !c->second.isDefault) return c->second.value;
    const auto r = p.resolutions_.find(id.v);
    if (b != nullptr && b->statics.count(id.v) != 0 && b->statics.at(id.v).folded) return b->statics.at(id.v).value;     // m8r5e14's
    if (b != nullptr && b->enumerators.count(id.v) != 0) return b->enumerators.at(id.v).first;     // `T::e`
    if (r != p.resolutions_.end() && (r->second.what == Parser::Resolved::Enumerator || (r->second.what == Parser::Resolved::StaticMember && r->second.serial == 1)))
        return r->second.value;
    const auto l = p.declaredLocals_.find(id.v);
    const Type *t = l != p.declaredLocals_.end() && l->second.type != nullptr ? l->second.type->unqualified() : nullptr;
    if (t != nullptr && b != nullptr) t = substitute(b->s, t).type;
    if (t != nullptr && t->isArray()) return t->length();
    return *has = false, 0;
}

// Work (1): the two bodies walked together, node for node where their shapes agree; the first constant apart, by its text.
std::string Templates::constantsApart(const std::string &symbol, syntax::NodeId read, syntax::NodeId replay) const {
    const syntax::Tree &st = p_.syntaxTree_;
    const std::map<std::string, Bound>::const_iterator b = bound_.find(symbol);
    std::vector<std::pair<syntax::NodeId, syntax::NodeId> > work(1, std::make_pair(read, replay));
    while (!work.empty()) {
        const syntax::NodeId a = work.back().first, y = work.back().second;
        work.pop_back();
        if (st.node(a).kind != st.node(y).kind || st.node(a).count != st.node(y).count) continue;     // a shape apart: the body check's
        bool hasA = false, hasY = false;
        const long long va = constantOf(b != bound_.end() ? &b->second : nullptr, a, &hasA), vy = constantOf(nullptr, y, &hasY);
        if (hasA != hasY || va != vy)
            return "a constant: '" + st.text(a) + "' " + (hasA ? std::to_string(va) : "none") + " for the replay's " + (hasY ? std::to_string(vy) : "none");
        for (std::uint32_t c = 0; c < st.node(a).count; c++) work.push_back(std::make_pair(st.child(a, c), st.child(y, c)));
    }
    return std::string();
}

// The replay's body of `symbol` held against the read's: a difference fails the unit by name, as builtApart does.
void Templates::constantsHeld(const std::string &symbol, syntax::NodeId replay, std::size_t start) {
    const std::map<std::size_t, syntax::NodeId>::const_iterator read = readBody_.find(start);
    if (read == readBody_.end() || !replay.valid() || p_.syntaxTree_.node(read->second).kind != p_.syntaxTree_.node(replay).kind) {
        madeCensus_["constants: no body to hold"]++;
        return;
    }
    const std::string apart = constantsApart(symbol, read->second, replay);
    madeCensus_[apart.empty() ? "constants: equal" : "constants: differ: " + apart]++;
    if (!apart.empty()) builtFailed_.push_back(placeAt(start) + apart);
}

// cx-m86g: the return type the function `symbol` was declared with, where the binding leaves it no dependent type.
const Type *Templates::instanceReturns(const std::string &symbol) const {
    for (const Signature &f : p_.lookup_.functions_)
        if (f.symbol == symbol && f.returns != nullptr && !p_.dependentType(f.returns)) return f.returns;
    return nullptr;
}

// Step 2's end: the function, its frame's alignment and the unit's records the replay's definition path leaves, made from the
// read alone; false - and replayed - where the read leaves what the made function does not carry.
bool Templates::madeWithoutReplay(const Specialization &sp, const Substituted &s, int startAlign, int alignHad, std::string *why, const PendingBody *member,
                                  const std::vector<std::string> *guards) {
    for (const Signature &f : p_.lookup_.functions_)     // slice 3w: its read kept the deleting form pushed beside it
        if (f.symbol == sp.symbol && f.isVirtual && f.name[0] == '~') return *why = "a virtual destructor, whose deleting form the replay emits", false;
    int raised = 0;
    std::vector<int> laid;
    const bool guarded = guards != nullptr && !guards->empty();
    std::vector<FrameEvent> frame = guarded ? guardedFrame(readFrames_[readAt(sp)], guards->size()) : readFrames_[readAt(sp)];
    const std::map<std::string, Bound>::const_iterator b = bound_.find(sp.symbol);
    // cx-m86g: a function's return type the read leaves dependent (a trailing decltype, `enable_if<..>::type`) is its instance's.
    struct ReturnsBack { const Type **at, *was; ~ReturnsBack() { *at = was; } } returnsBack = { &frameReturns_, frameReturns_ };
    frameReturns_ = member == nullptr ? instanceReturns(sp.symbol) : nullptr;
    *why = layFrame(frame, std::vector<FrameEvent>(), s, startAlign, &raised, &laid, b != bound_.end() ? &b->second : nullptr);
    if (!why->empty()) return *why = "the frame: " + *why, false;
    // m8r5e11: [except.spec]/9's wrap, as wrapUp lays it where the body has no pads - its pointer slot, then the frame laid again
    const bool wraps = member != nullptr && b != bound_.end() && throwsWrapped(b->second, readAt(sp), guarded);
    if (wraps && !(*why = layFrame(frame = guardedFrame(frame, 1), std::vector<FrameEvent>(), s, startAlign, &raised, &laid, &b->second)).empty())
        return *why = "the frame: " + *why, false;
    for (std::map<std::uint32_t, std::size_t>::const_iterator c = b != bound_.end() ? b->second.calls.begin() : std::map<std::uint32_t, std::size_t>::const_iterator();
         b != bound_.end() && c != b->second.calls.end(); ++c) {     // a `T()`'s defaults, for the lowering's construct (Typer::memberDefault)
        const std::map<std::size_t, DefaultsRead>::const_iterator d = defaultsRead_.find(c->second);
        if (d != defaultsRead_.end() && d->second.group.valid() && p_.syntaxTree_.node(syntax::NodeId(c->first)).kind == syntax::Kind::Cast)
            p_.memberDefaults_[sp.symbol + "|^$tmp:" + std::to_string(c->first)] = d->second.group, defaultsWithin(d->second, sp.symbol);
    }
    // `id_ = Id(n);`, a prvalue the read built whole: its defaults the read's, and those of a temporary within them.
    const std::map<std::size_t, syntax::NodeId>::const_iterator body = readBody_.find(readAt(sp));
    std::vector<syntax::NodeId> within;
    if (body != readBody_.end()) within.push_back(body->second);
    while (!within.empty()) {
        const syntax::NodeId n = within.back();
        within.pop_back();
        const std::unordered_map<std::uint32_t, syntax::NodeId>::const_iterator g = p_.temporaryGroups_.find(n.v);
        if (g != p_.temporaryGroups_.end() && p_.memberDefaults_.insert(std::make_pair(sp.symbol + "|^$tmp:" + std::to_string(n.v), g->second)).second)
            within.push_back(g->second);
        for (std::uint32_t i = 0; i < p_.syntaxTree_.node(n).count; i++) within.push_back(p_.syntaxTree_.child(n, i));
    }
    for (std::map<std::uint32_t, Deleted>::const_iterator n = b != bound_.end() ? b->second.deletes.begin() : std::map<std::uint32_t, Deleted>::const_iterator();
         b != bound_.end() && n != b->second.deletes.end(); ++n)     // a value-initialised placement new's defaults (Lowering::newExpression)
        if (n->second.defaulted != static_cast<std::size_t>(-1))
            p_.memberDefaults_[sp.symbol + "|^$new:" + std::to_string(p_.syntaxTree_.node(syntax::NodeId(n->first)).loc)] = defaultsRead_.at(n->second.defaulted).group;
    std::vector<Function> own;
    if (!(*why = madeFromRead(sp, s, frame, laid, &own)).empty()) return false;
    if (member != nullptr) memberNamed(*member, &own.back());
    if (guarded || guardLaid_ || wraps) own.back().setHasLandingPads(true);     // step 31b: also a guarded placement new's newStorage pad
    if (member != nullptr && own.back().hasLandingPads()) p_.mayThrow_++;     // step 33: its pads' call, which the replay counted
    if (wraps) p_.typeIndexFor(std::string()), p_.noexceptWraps_.insert(sp.symbol), p_.wrappedBodies_.insert(sp.symbol);
    p_.current_->functions.push_back(std::move(own.back()));
    for (std::size_t q = 0; q < p_.lookup_.functions_.size(); q++)
        if (p_.lookup_.functions_[q].symbol == sp.symbol) p_.lookup_.functions_[q].defined = true;
    if (member == nullptr) p_.discardableInline_.insert(sp.symbol);     // a specialization's member is not discardable
    if (raised > alignHad) p_.frameAligns_[sp.symbol] = raised;
    p_.frameAlign_ = std::max(startAlign, raised);
    unreplayed_.insert(sp.symbol);
    madeUses(sp.symbol);
    for (std::size_t q = guarded ? guards->size() : 0; q-- > 0;) p_.noteChosen((*guards)[q]);     // the pads', last member first
    return true;
}

// A read-made constructor's frame with the slot each guarded member's pad takes on Itanium (wrapCleanups's exception pointer),
// allocated as assemble does, after the body's steps and before the frame's size; Microsoft's funclets take none.
std::vector<FrameEvent> Templates::guardedFrame(const std::vector<FrameEvent> &read, std::size_t guards) const {
    std::vector<FrameEvent> out = read;
    std::size_t end = out.size();
    while (end-- > 0 && out[end].kind != 'e') {}
    if (end >= out.size() || p_.target_.microsoftNames()) return out;
    const FrameEvent slot = { 'a', p_.types_.pointerTo(p_.types_.get(Kind::Void)), 0, 0, 0, std::string(), false, 0, nullptr, 0, false, 0 };
    for (std::size_t q = 0; q < guards; q++) out.insert(out.begin() + static_cast<std::ptrdiff_t>(end), slot);
    return out;
}

// m8r5e11: wrapUp's [except.spec]/9 wrap over a noexcept member whose deduced call may throw, where layFrame's last laid no pads.
bool Templates::throwsWrapped(const Bound &b, std::size_t start, bool guarded) const {
    const std::map<std::size_t, std::size_t>::const_iterator f = readFnAt_.find(start);
    return b.throws && !guarded && !guardLaid_ && !ownedPads_ && !p_.target_.microsoftNames() && f != readFnAt_.end() &&
           !readFns_[f->second].hasLandingPads();
}

// [except.spec]/9's wrap the replay gives a noexcept body whose read made no pads: mayThrow_ is cleared once per replayInlineBodies
// call, not per body, so a call in a body replayed before it wraps this one too. Its read cannot know that order: it replays.
bool Templates::wrapInherited(const PendingBody &body) const {
    const std::map<std::size_t, std::size_t>::const_iterator f = readFnAt_.find(readOf(body));
    return throwsBefore_.count(body.start) != 0 && !p_.target_.microsoftNames() && f != readFnAt_.end() &&
           readFns_[f->second].isNoexcept() && !readFns_[f->second].hasLandingPads();
}

// Slice 3b, step 2: a covered member body owed no replay, made from its read where its replay would stand in the batch, so its
// frame starts where the last one left frameAlign_ - a constructor and a destructor too (memberNamed); what the read cannot carry replays.
bool Templates::madeMember(const PendingBody &body) {
    if (p_.mayThrow_ > 0) throwsBefore_.insert(body.start);     // asked before every replayed body, as wrapUp will ask at its end
    else throwsBefore_.erase(body.start);
    const std::map<std::size_t, std::pair<std::string, Substituted> >::iterator m = memberMade_.find(body.start);
    if (m == memberMade_.end() || body.which >= p_.lookup_.functions_.size() || p_.lookup_.functions_[body.which].symbol != m->second.first) return false;
    const Substituted s = m->second.second;
    memberMade_.erase(m);
    struct ShiftBack { std::size_t *at, was; ~ShiftBack() { *at = was; } } shiftBack = { &memberShift_, memberShift_ };
    memberShift_ = s.readShift;
    Specialization sp;
    sp.start = readOf(body);
    sp.symbol = p_.lookup_.functions_[body.which].symbol;
    const std::map<std::string, int>::const_iterator had = p_.frameAligns_.find(sp.symbol);
    const int startAlign = p_.frameAlign_;
    std::vector<std::string> held;     // step 28d: a held body its const fold calls, made here - just before its caller, as the replay's fold makes it
    foldsHeld(sp.symbol, &held);
    for (std::size_t h = 0; h < held.size(); h++)
        if (p_.constant_.instantiateForConstant(held[h], false)) replayCensus_["member: a held callee the fold makes ahead, made before its caller"]++;
    std::string why;
    Built built;     // its members' constructors noted and recorded as the replay's constructMember does
    std::vector<std::string> guards, pads;     // pads: every base's and class member's destructor the replay's pads call
    bool cx = p_.constant_.constexprCtorSymbols_.count(sp.symbol) != 0;     // slice 3y: a constexpr member replays by name
    for (std::size_t t = body.start; t < p_.tokens_.size() && !p_.tokens_[t].is("(") && !cx; t++) cx = p_.tokens_[t].is("constexpr");
    long long folded = 0;     // R5 (m8r5k8): a constexpr member's constant, folded on the typed tree under the binding
    why = cx ? constexprMade(body, sp.symbol, &folded) : std::string();
    if (why.empty()) why = wrapInherited(body) ? "a noexcept body wrapped by the calls of the bodies before it" : foldsHeld(sp.symbol);
    if (why.empty()) why = membersBuilt(body, sp.symbol, &built, &guards, s, &pads);
    for (std::size_t q = 0; why.empty() && q < built.size(); q++) {
        p_.noteChosen(built[q].second.symbol);
        p_.keepMemberBuilt(built[q].first, Parser::MemberBuilt{ built[q].second.symbol, built[q].second.signature, built[q].second.defaulted, built[q].second.zeroed });
    }
    const std::map<std::string, Bound>::const_iterator shaped = bound_.find(sp.symbol);
    const int mayThrow = p_.mayThrow_;
    for (std::size_t q = 0; why.empty() && shaped != bound_.end() && q < shaped->second.closures.size(); q++) {     // before it, as the replay's stand
        const PendingBody &c = shaped->second.closures[q];
        const std::string &symbol = p_.lookup_.functions_[c.which].symbol;
        memberMade_[c.start] = std::make_pair(symbol, bound_.at(symbol).s);
        p_.mayThrow_ = 0;
        if (!madeMember(c)) why = "a lambda whose call operator the read cannot carry";
        memberMade_.erase(c.start);
    }
    p_.mayThrow_ = mayThrow, p_.frameAlign_ = startAlign;
    const bool memberTemplate = p_.lookup_.functions_[body.which].fromTemplate;     // madeMemberTemplate's, its door's count
    const bool lambda = p_.localClassOwner_.count(body.tag) != 0 && body.key == body.tag + "::operator()";     // no member of the door's count
    if (why.empty() && madeWithoutReplay(sp, s, startAlign, had != p_.frameAligns_.end() ? had->second : 0, &why, &body, &guards)) {
        replayCensus_[lambda ? "lambda: substituted with no replay" : memberTemplate ? "member template: substituted with no replay" : "member: substituted with no replay"]++;
        for (std::size_t q = pads.size(); q-- > 0;) p_.noteChosen(pads[q]);     // used where the replay's pads use them, the read's too
        if (!cx) return true;
        ConstexprFn fn;     // what the definition's path keeps (ParserTopLevel's constexprBody), its value the fold's
        fn.made = true;
        fn.madeValue = folded;
        fn.pos = p_.current_->functions.back().pos();
        for (const Param &q : p_.current_->functions.back().params()) fn.slots.push_back(q.offset);
        p_.constant_.constexprFns_[sp.symbol] = fn;
        return true;
    }
    if (memberTemplate) countWhy(MemberTemplate, "replayed: " + why);
    else replayCensus_[(lambda ? "lambda: replayed: " : "member: replayed: ") + why]++;
    return false;
}

// R5 (m8r5k8): a body a constant asks for ahead of its batch, typed as the batch's member door types it (memberShape), so
// madeMember may make it from its read; under -check=templates it replays, as the batch's do.
void Templates::aheadShaped(const Specialization &sp, const PendingBody &body) {
    const std::map<std::string, Substituted>::const_iterator c = coveredClass_.find(sp.key);
    if (!substitute_ || checkBodies_ || c == coveredClass_.end() || body.which >= p_.lookup_.functions_.size()) return;
    Bound made;
    const Substituted &s = coveredFor(sp, c->second);
    if (memberShape(sp, body, s, &made).compare(0, 8, "covered:") != 0) return;
    bound_[p_.lookup_.functions_[body.which].symbol] = made;
    memberMade_[body.start] = std::make_pair(p_.lookup_.functions_[body.which].symbol, made.s);
}

// R5 (m8r5k8): foldUnder's operators over constantOf's leaves and int literals, each value in int; a `sizeof` leaf is unsigned,
// so a value below 0 beside one refuses rather than fold as int would.
bool Templates::madeConstant(const Bound &b, syntax::NodeId id, int depth, bool *sized, long long *out) const {
    const syntax::Tree &st = p_.syntaxTree_;
    const syntax::Node n = st.node(id);
    const std::string op = st.text(id);
    bool has = false;
    long long a = 0, c = 0;
    if (depth > 64) return false;
    *out = constantOf(&b, id, &has);
    if (n.kind == syntax::Kind::Sizeof) *sized = true;
    if (has) {
    } else if (n.kind == syntax::Kind::IntLit) {
        const std::unordered_map<std::uint32_t, Parser::LiteralRead>::const_iterator lit = p_.literalTokens_.find(id.v);
        if (lit == p_.literalTokens_.end()) return false;
        const Token &t = lit->second.token;
        if (t.kind != TokenKind::Num || t.isFloat || t.isChar || t.suffixU || t.suffixL || t.suffixLL || t.value < 0) return false;
        *out = t.value;
    } else if ((n.kind == syntax::Kind::Paren || n.kind == syntax::Kind::Unary) && n.count == 1) {
        if (!madeConstant(b, st.child(id, 0), depth + 1, sized, &a)) return false;
        if (n.kind == syntax::Kind::Paren || op == "+") *out = a;
        else if (op == "-") *out = -a;
        else if (op == "!") *out = !a;
        else return false;
    } else if (n.kind == syntax::Kind::Binary && n.count == 2) {
        if (!madeConstant(b, st.child(id, 0), depth + 1, sized, &a) || !madeConstant(b, st.child(id, 1), depth + 1, sized, &c)) return false;
        if ((op == "/" || op == "%") && (c == 0 || (a == INT_MIN && c == -1))) return false;
        if (op == "+") *out = a + c; else if (op == "-") *out = a - c; else if (op == "*") *out = a * c;
        else if (op == "/") *out = a / c; else if (op == "%") *out = a % c;
        else if (op == "&") *out = a & c; else if (op == "|") *out = a | c; else if (op == "^") *out = a ^ c;
        else if (op == "<") *out = a < c; else if (op == ">") *out = a > c; else if (op == "<=") *out = a <= c;
        else if (op == ">=") *out = a >= c; else if (op == "==") *out = a == c; else if (op == "!=") *out = a != c;
        else if (op == "&&") *out = a && c; else if (op == "||") *out = a || c;
        else return false;
        if (*sized && (a < 0 || c < 0)) return false;
    } else {
        return false;
    }
    return *out >= (*sized ? 0 : INT_MIN) && *out <= INT_MAX;
}

// R5 (m8r5k8): a constexpr member function whose one `return` the typed tree folds under the binding (constantOf), made from
// its read; what folds to no constant, a constructor's steps, and a value no integer return holds replay, by name.
std::string Templates::constexprMade(const PendingBody &body, const std::string &symbol, long long *out) const {
    const std::string no = "a constexpr member, whose constant the definition's path keeps: ";
    if (p_.constant_.constexprCtorSymbols_.count(symbol) != 0) return no + "a constructor's steps";
    const Type *r = body.which < p_.lookup_.functions_.size() ? p_.lookup_.functions_[body.which].returns : nullptr;
    if (r == nullptr || p_.dependentType(r) || !r->unqualified()->isInteger()) return no + "a return type other than an integer";
    const syntax::Tree &st = p_.syntaxTree_;
    const std::map<std::size_t, syntax::NodeId>::const_iterator fn = readBody_.find(readOf(body));
    const std::map<std::string, Bound>::const_iterator b = bound_.find(symbol);
    if (fn == readBody_.end() || b == bound_.end()) return no + "no bound read";
    std::uint32_t n = st.node(fn->second).count;
    while (n > 0 && st.node(st.child(fn->second, n - 1)).kind != syntax::Kind::Block) n--;
    const syntax::NodeId block = n > 0 ? st.child(fn->second, n - 1) : syntax::NodeId();
    if (!block.valid() || st.node(block).count != 1 || st.node(st.child(block, 0)).kind != syntax::Kind::Return ||
        st.node(st.child(block, 0)).count != 1) return no + "a body other than one return of a value";
    bool sized = false;
    long long v = 0;
    if (!madeConstant(b->second, st.child(st.child(block, 0), 0), 0, &sized, &v)) return no + "a return the typed tree folds to no constant";
    const Type *t = r->unqualified();
    const int size = t->size(p_.target_);
    if (size >= 8 && !t->isBool() && !t->isSigned(p_.target_) && v < 0) return no + "an unsigned value past long long's";
    if (t->isBool() || size >= 8) {
        *out = t->isBool() ? (v != 0 ? 1 : 0) : v;
        return std::string();
    }
    const unsigned long long mask = (1ULL << (size * 8)) - 1;
    unsigned long long u = static_cast<unsigned long long>(v) & mask;
    if (t->isSigned(p_.target_) && (u >> (size * 8 - 1)) != 0) u |= ~mask;
    *out = static_cast<long long>(u);
    return std::string();
}

// The replay folds a const arithmetic local's initialiser, and a call there to a body still held makes that body at once
// (Constexpr::instantiateForConstant), ahead of its batch: the made body would emit it later. Such a body replays. The fold
// goes left to right and stops at a name that is no constant, so a call after one is never reached.
std::string Templates::foldsHeld(const std::string &symbol, std::vector<std::string> *held) const {
    const syntax::Tree &st = p_.syntaxTree_;
    const Bound &b = bound_.at(symbol);
    std::set<std::string> callees;
    for (std::vector<syntax::NodeId> work(1, b.read); !work.empty(); ) {
        const syntax::NodeId id = work.back();
        work.pop_back();
        const syntax::Node n = st.node(id);
        for (std::uint32_t c = 0; c < n.count; c++) work.push_back(st.child(id, c));
        const std::unordered_map<std::uint32_t, Local>::const_iterator l = n.kind == syntax::Kind::Var ? p_.declaredLocals_.find(id.v) : p_.declaredLocals_.end();
        if (l == p_.declaredLocals_.end() || n.count != 1 || l->second.type == nullptr) continue;
        const Type *t = p_.dependentType(l->second.type) ? substitute(b.s, l->second.type).type : l->second.type;
        if (t == nullptr || !t->isConst() || !(t->isInteger() || t->isFloating())) continue;
        std::function<bool(syntax::NodeId)> reach = [&](syntax::NodeId e) {
            const syntax::Node en = st.node(e);
            const std::unordered_map<std::uint32_t, Parser::Resolved>::const_iterator r = p_.resolutions_.find(e.v);
            if (en.kind == syntax::Kind::Name && r != p_.resolutions_.end() && r->second.what == Parser::Resolved::Local &&
                (r->second.type == nullptr || !r->second.type->isConst()))
                return false;
            if (en.kind == syntax::Kind::Call) {
                const std::map<std::uint32_t, std::size_t>::const_iterator k = b.calls.find(e.v);
                if (k != b.calls.end()) callees.insert(p_.lookup_.functions_[k->second].symbol);
                else if (r != p_.resolutions_.end() && r->second.what == Parser::Resolved::Call) callees.insert(symbolUnder(r->second.symbol));
            }
            for (std::uint32_t c = 0; c < en.count; c++)
                if (!reach(st.child(e, c))) return false;
            return true;
        };
        reach(st.child(id, 0));
    }
    bool any = false;
    for (std::set<std::string>::const_iterator c = callees.begin(); c != callees.end(); ++c)
        if (heldBody(*c)) { any = true; if (held != nullptr) held->push_back(*c); }
    return any ? "a const local's initialiser calling a held member body, which the replay's fold makes ahead of its batch" : std::string();
}

// Whether `symbol` is a class specialization's member body still held for its batch.
bool Templates::heldBody(const std::string &symbol) const {
    for (std::size_t i = 0; i < specializations_.size(); i++)
        for (std::size_t q = 0; specializations_[i].isClass && q < specializations_[i].bodies.size(); q++) {
            const std::size_t w = specializations_[i].bodies[q].which;
            if (w < p_.lookup_.functions_.size() && p_.lookup_.functions_[w].symbol == symbol) return true;
        }
    return false;
}

// A constructor made from the read builds each class-typed member the list leaves as the replay's constructMember does: by its
// class's default constructor - here one taking nothing, public; what is not that replays the body. Keyed as memberBuilt_.
std::string Templates::membersBuilt(const PendingBody &body, const std::string &symbol, Built *out, std::vector<std::string> *guards,
                                    const Substituted &s, std::vector<std::string> *pads) {
    const Type *const cls = p_.lookup_.findTypedef(body.tag);
    // the class read: an ordinary class's member template was read in the class itself
    const Type *const read = !s.from.empty() && s.from.back()->isStructOrUnion() ? s.from.back() : cls;
    if (cls == nullptr || body.key != Parser::constructorKey(body.tag)) return std::string();
    const syntax::Tree &st = p_.syntaxTree_;
    const std::map<std::string, Bound>::const_iterator b = bound_.find(symbol);
    std::map<std::string, syntax::NodeId> named;     // R5-m: the list's entries, by the member each names
    for (std::uint32_t q = 0; b != bound_.end() && q < st.node(b->second.read).count; q++)
        if (st.node(st.child(b->second.read, q)).kind == syntax::Kind::MemInit) named[st.text(st.child(b->second.read, q))] = st.child(b->second.read, q);
    if (cls->hasVptr() || !cls->bases().empty()) {     // an empty list builds its bases too ([class.base.init]/8), guarded
        const std::string why = basesBuilt(body.tag, cls, read, symbol, out, guards, named, s, b != bound_.end() ? &b->second : nullptr, pads);
        if (!why.empty()) return why;
    }
    for (const Member &m : cls->members()) {
        const Type *mc = m.declaredIn == nullptr ? p_.constructedClass(m) : nullptr;
        if (mc == nullptr) continue;
        if (cls->kind() == Kind::Union || m.anonUnion != nullptr || m.type->isArray() || p_.memberInit_.count(body.tag + "::" + m.name) != 0)
            return "a class-typed member in a union or an array, or with an initialiser of its own";
        const std::map<std::string, syntax::NodeId>::const_iterator e = named.find(m.name);
        const Signature *c = e != named.end() ? nullptr : p_.classes_.defaultConstructorOf(mc);
        std::string key = symbol + "|" + m.name + "|0";
        const Signature *defaulted = e != named.end() && st.node(e->second).count == 0 ? defaultedDefault(mc) : nullptr;
        if (defaulted != nullptr) c = defaulted;
        else if (e != named.end()) {
            const std::string why = memberConstructor(e->second, mc, s, b->second, &c);
            if (!why.empty()) return why;
            if (st.node(e->second).count != 0) key = symbol + "|" + m.name + "|" + std::to_string(st.node(e->second).loc);     // `: m()` as none
        } else if (c == nullptr || c->access != Access::Public || c->deleted || !c->params.empty())
            return "a class-typed member whose default constructor takes defaults or is not public";
        const bool zeroed = e != named.end() && st.node(e->second).count == 0 && c != nullptr && c->implicit;     // [dcl.init]/8
        // One with a destructor guards the rest as the replay's assemble does: its destructor is the pad's, public and not deleted -
        // a slot the read lays itself where its class was no parameter's (its pads then replay the body: madeFromRead).
        const Signature *d = p_.destructorOf(mc);
        if (d != nullptr && (d->access != Access::Public || d->deleted || mc->hasVirtualBase()))
            return "a class-typed member whose destructor is not public or destroys virtual bases";
        const Member *had = read != nullptr ? read->findMember(m.name) : nullptr;
        if (guardOwed(mc, had != nullptr ? had->type : nullptr)) guards->push_back(d->symbol);
        if (d != nullptr && pads != nullptr) pads->push_back(d->symbol);
        std::vector<const Type *> ps(1, p_.types_.pointerTo(mc));
        if (c == nullptr) {     // copied as its bytes (constructMember's `$bytes`), its signature the member's type
            out->push_back(std::make_pair(key, BuiltBy{ "$bytes", m.type, false, false }));
            continue;
        }
        ps.insert(ps.end(), c->params.begin(), c->params.end());
        out->push_back(std::make_pair(key, BuiltBy{ c->symbol, p_.types_.functionType(p_.types_.get(Kind::Void), ps, false), zeroed, defaulted != nullptr }));
        if (defaulted != nullptr)
            p_.memberDefaults_[symbol + "|^." + m.name] = defaultsOf(static_cast<std::size_t>(defaulted - &p_.lookup_.functions_[0]), mc)->group;
    }
    return std::string();
}

// R5-m step 8, [class.base.init]/13: each base by its default constructor (C2), guarded by its D2, then the vptrs - recorded as
// the replay's assemble records them (`^B`, `~B`, vptrStores_), so the lowering's memberInits builds them in that order.
std::string Templates::basesBuilt(const std::string &tag, const Type *cls, const Type *read, const std::string &symbol, Built *out,
                                  std::vector<std::string> *guards, const std::map<std::string, syntax::NodeId> &named, const Substituted &s,
                                  const Bound *bound, std::vector<std::string> *pads) {
    if (cls->hasVirtualBase()) return "a class with a base or a vptr: a virtual base, which the replay's constructor splits";
    // R5 (m8r5k31): a base's entry by its tag, its own name or its template's (`__atomic_base<T>` for `__atomic_base<int>`).
    const auto namesBase = [&](const std::string &e, const Type *bt) {
        return cls->findMember(e) == nullptr && (bt->tag() == e || bt->localName() == e ||
               (bt->isSpecialization() && bt->templateName() == e.substr(0, e.find('<'))));
    };
    for (std::size_t q = 0; q < cls->bases().size(); q++) {
        const Type *base = cls->bases()[q].type;
        syntax::NodeId entry;
        for (std::map<std::string, syntax::NodeId>::const_iterator e = named.begin(); e != named.end(); ++e) {
            if (!namesBase(e->first, base->unqualified())) continue;
            for (std::size_t o = 0; o < cls->bases().size(); o++)
                if (o != q && namesBase(e->first, cls->bases()[o].type->unqualified())) return "a class with a base or a vptr: an entry naming two bases of one template";
            entry = e->second;
        }
        if (p_.lookup_.overloadsOf(Parser::constructorKey(base->tag())) == nullptr) {
            if (entry.valid()) return "a class with a base or a vptr: a base's entry, of a base with no constructor of its own";
            continue;
        }
        const Signature *dc = nullptr;
        if (entry.valid()) {     // `: B(args)`, chosen from the typed arguments as a class member's is (memberConstructor)
            const std::string why = bound == nullptr || p_.takesVtt(base) ? std::string("one unbound or handed a VTT") : memberConstructor(entry, base, s, *bound, &dc);
            if (!why.empty()) return "a class with a base or a vptr: a base's entry: " + why;
            if (dc == nullptr) return "a class with a base or a vptr: a base's entry copying it as its bytes";
        } else {
            dc = p_.classes_.defaultConstructorOf(base);
            if (dc == nullptr || dc->access == Access::Private || dc->deleted || !dc->params.empty())
                return "a class with a base or a vptr: a base whose default constructor takes defaults, is private or deleted";
        }
        p_.noteChosen(dc->symbol);     // the replay's markUsed
        std::vector<const Type *> ps(1, p_.types_.pointerTo(base));
        ps.insert(ps.end(), dc->params.begin(), dc->params.end());
        const Type *self = ps[0], *sig = p_.types_.functionType(p_.types_.get(Kind::Void), std::vector<const Type *>(1, self), false);
        out->push_back(std::make_pair(symbol + "|^" + base->tag() + "|0",
                                      BuiltBy{ p_.linkage_.baseConstructorSymbol(*dc, base), p_.types_.functionType(p_.types_.get(Kind::Void), ps, false), false, false }));
        const Signature *d = p_.destructorOf(base);
        if (d == nullptr) continue;
        std::string dtor = d->symbol;
        if (!p_.target_.microsoftNames()) itaniumDestructorName(base->tag(), base, false, &dtor);
        out->push_back(std::make_pair(symbol + "|~" + base->tag() + "|0", BuiltBy{ dtor, sig, false, false }));
        if (guardOwed(base, read != nullptr && q < read->bases().size() ? read->bases()[q].type : nullptr)) guards->push_back(d->symbol);
        if (pads != nullptr) pads->push_back(d->symbol);
    }
    if (!cls->hasVptr() || p_.vptrStores_.count(symbol) != 0) return std::string();
    std::vector<sema::VptrStore> stores;
    p_.classes_.storeVptrs(tag, cls, 0, &stores);     // its Ast steps unused: the lowering reads the stores
    p_.vptrStores_[symbol] = stores;
    return std::string();
}

// Whether class `d` has `b` among its bases, at any depth.
static bool basedOn(const Type *d, const Type *b) {
    for (const Type::BaseSpec &k : d->bases()) if (k.type->unqualified() == b || basedOn(k.type->unqualified(), b)) return true;
    return false;
}

// A base or class member of class `built` guards what follows it with a pad of the replay's assemble (wrapCleanups's slot); the
// read laid that slot itself where its own `asRead` (null if none) had a destructor.
bool Templates::guardOwed(const Type *built, const Type *asRead) const {
    return p_.destructorOf(built) != nullptr && (asRead == nullptr || !p_.memberHasDestructor(asRead));
}

// A constructor's guards as assemble lays them - each non-virtual base and class member - counted where membersBuilt stops.
std::size_t Templates::guardsOwed(const PendingBody &body, const Substituted &s) const {
    const Type *const read = !s.from.empty() && s.from.back()->isStructOrUnion() ? s.from.back() : nullptr;
    const Type *const cls = p_.lookup_.findTypedef(body.tag);
    if (cls == nullptr || body.key != Parser::constructorKey(body.tag)) return 0;
    std::size_t owed = 0;
    for (std::size_t q = 0; q < cls->bases().size(); q++)
        owed += !cls->bases()[q].isVirtual && guardOwed(cls->bases()[q].type, read != nullptr && q < read->bases().size() ? read->bases()[q].type : nullptr);
    for (const Member &m : cls->members()) {
        const Type *mc = m.declaredIn == nullptr && !m.type->isArray() ? p_.constructedClass(m) : nullptr;
        const Member *had = read != nullptr ? read->findMember(m.name) : nullptr;
        owed += mc != nullptr && guardOwed(mc, had != nullptr ? had->type : nullptr);
    }
    return owed;
}

// R5-m: the constructor `: m(args)` builds a class member of `mc` by, chosen from the arguments typed under the binding as the
// replay's constructMember resolves them - one public, not deleted, taking them all as they are; null where `mc` is copied as bytes.
// `: m(std::move(v))`, a call returning `M &&`, is an xvalue of M built as the cast's (a const one's copy replays).
std::string Templates::memberConstructor(syntax::NodeId init, const Type *mc, const Substituted &s, const Bound &b, const Signature **chosen) {
    const syntax::NodeId a = p_.syntaxTree_.node(init).count == 1 ? p_.syntaxTree_.child(init, 0) : syntax::NodeId();
    const std::map<std::uint32_t, std::size_t>::const_iterator x = a.valid() ? b.calls.find(a.v) : b.calls.end();
    const Type *xr = x != b.calls.end() ? p_.lookup_.functions_[x->second].returns : nullptr;
    if (movedMember(init, mc, s) || (xr != nullptr && xr->isRValueReference() && xr->referent() == mc->unqualified()))
        return movedConstructor(mc, chosen);
    std::vector<const Type *> argTypes;
    const std::string why = callArgTypes(init, s, &b.calls, &argTypes, 0);
    if (!why.empty()) return "a class member's mem-initialiser: " + why;
    bool nested = false;     // a member whose own constructor template the replay's trial makes: `pair<pair<A, B>, C>`'s, made first as its resolution makes them
    for (const Member &n : mc->members()) {
        const Type *nc = n.declaredIn == nullptr && !n.type->isArray() ? p_.constructedClass(n) : nullptr;
        nested = nested || (nc != nullptr && templateDeduces(Parser::constructorKey(nc->tag()), {p_.types_.referenceTo(p_.types_.withConst(nc))}));
    }
    if (!nested && (*chosen = constCopy(mc, argTypes)) != nullptr) return std::string();     // `: first(p.first)` of a const pair: its copy, no template's trial
    const std::vector<bool> zeros = zeroLiterals(p_.syntaxTree_, init, 0);
    // A loser a converting constructor template reaches (`pair<K, V>`'s beside `pair<const K, V>`'s copy) is ranked with its templates
    // made, as the replay's constructMember makes them; a winner that needs one still replays (rankedBest).
    std::map<std::uint32_t, std::pair<std::size_t, const Type *> > none, *const outerReturned = returnsConverted_;
    if (returnsConverted_ == nullptr) returnsConverted_ = &none;
    if (nested) instantiateConstructorTemplates(mc, argTypes, p_.syntaxTree_.node(init).loc);
    const std::string ranked = constructorFor(mc, argTypes, "a class member's mem-initialiser", chosen, Ranking::over(&zeros).withTemplatesMade(nested));
    returnsConverted_ = outerReturned;
    return ranked;
}

// The constructor of `mc` the bound argument types choose, as memberConstructor's and a temporary's (R5-e); `what` names the use.
std::string Templates::constructorFor(const Type *mc, const std::vector<const Type *> &argTypes, const std::string &what, const Signature **chosen,
                                      const Ranking &how) {
    const Type *one = argTypes.size() == 1 ? (argTypes[0]->isReference() ? argTypes[0]->referent() : argTypes[0])->unqualified() : nullptr;
    if (how.converting && one != mc) one = nullptr;     // another class's object goes to the constructors (boundClassNew's)
    // m8r5e49: a class no copy of `mc` can take (`lock_guard<mutex> h(m_)`) goes to the constructors
    if (one != nullptr && one->isStructOrUnion() && p_.classes_.copyConstructorOf(mc) == nullptr && p_.classes_.moveConstructorOf(mc) == nullptr &&
        (one == mc || basedOn(one, mc))) {
        *chosen = nullptr;
        const bool xvalue = how.moved != nullptr && how.moved->size() == 1 && how.moved->front() == 0;     // `C(std::move(c))`: its bytes too
        if (one == mc && (argTypes[0]->isReference() || xvalue)) return std::string();
        return what + " of a class copied as bytes, from another class";
    }
    const std::string key = Parser::constructorKey(mc->tag());
    const std::vector<std::size_t> *set = p_.lookup_.overloadsOf(key);
    if (set == nullptr) return what + " of a class with no constructor of its own";
    if (!how.templatesMade && templateDeduces(key, argTypes)) return what + " a constructor template deduces for";
    std::size_t best = 0;
    const std::string ranked = rankedBest(*set, argTypes, what, &best, how);
    if (!ranked.empty()) return ranked;
    const Signature &f = p_.lookup_.functions_[best];
    std::vector<const Type *> bound = argTypes;     // builtWinner's: a value of no class, the parameter's class temporary its constructor makes
    for (std::size_t q = 0; how.builtWinner && q < f.params.size() && q < bound.size(); q++) {
        const Type *pc = (f.params[q]->isReference() ? f.params[q]->referent() : f.params[q])->unqualified();
        if (pc->isStructOrUnion() && !(bound[q]->isReference() ? bound[q]->referent() : bound[q])->unqualified()->isStructOrUnion()) bound[q] = pc;
    }
    if (f.access != Access::Public || f.deleted || (!how.defaults && argTypes.size() != f.params.size()) ||
        !bindsAsItIs(f, bound, true, how.copies, how.moved, how.builtWinner))
        return what + " by a constructor not public, with defaults, or over a reference that binds no lvalue as it is";
    *chosen = &f;
    return std::string();
}

// R5-m: `: m(static_cast<T &&>(x))`, an xvalue of the member's own class `mc` under the binding ([expr.static.cast]/3) - pair's.
bool Templates::movedMember(syntax::NodeId init, const Type *mc, const Substituted &s) const {
    const syntax::Tree &st = p_.syntaxTree_;
    const syntax::NodeId a = st.node(init).count == 1 ? st.child(init, 0) : syntax::NodeId();
    if (!a.valid() || st.node(a).kind != syntax::Kind::Cast || st.text(a).compare(0, 12, "static_cast<") != 0) return false;
    const std::unordered_map<std::uint32_t, std::pair<const Type *, bool> >::const_iterator c = p_.refCastTypes_.find(a.v);
    if (c == p_.refCastTypes_.end()) return false;
    const std::pair<const Type *, bool> under = castUnder(s, c->second);
    return under.second && under.first != nullptr && under.first->unqualified() == mc;
}

// The constructor an xvalue of `mc` builds it by, ranked as an rvalue of its class ([over.ics.rank]/3.2.3: `C &&` over `const C &`).
std::string Templates::movedConstructor(const Type *mc, const Signature **chosen) {
    const std::string key = Parser::constructorKey(mc->tag());
    const std::vector<std::size_t> *set = p_.lookup_.overloadsOf(key);
    const Signature *mv = p_.classes_.moveConstructorOf(mc);
    // R5 (m8r5e44): a trivial implicit move ([class.copy]/9 - nothing user-declared) is that `C(C &&)` too: bytes, as pair<int, int>'s.
    const Parser::Defaulted df = p_.defaultedFor(mc->tag());
    const bool trivialMove = mv == nullptr && p_.classes_.copyConstructorOf(mc) == nullptr && p_.classes_.copyAssignOf(mc) == nullptr &&
                             p_.destructorOf(mc) == nullptr && !df.copyCtor.is && !df.moveCtor.is && !df.copyAssign.is && !df.moveAssign.is && !df.dtor.is;
    bool scalars = trivialMove && mc->isStructOrUnion() && mc->bases().empty() && !mc->hasVptr();     // m8r5e60: [class.copy]/12
    for (const Member &m : mc->members()) scalars = scalars && m.type != nullptr && m.type->innermostElement()->isScalar();
    if (set == nullptr && scalars) { *chosen = nullptr; return std::string(); }
    if (set == nullptr) return "a class member's mem-initialiser from an xvalue of a class with no constructor of its own";
    const std::vector<const Type *> argTypes(1, mc);     // an xvalue travels to deduction as its type, a prvalue's spelling
    // A deduced template's parameter is then `C &&` at best, which ties with a written `C(C &&)` that wins as no template
    // ([over.match.best]/1.6), or a binding ranked below it ([over.ics.rank]/3.2.3, 3.2.6).
    const bool moves = mv != nullptr && !mv->fromTemplate && mv->params[0]->referent() == mc->unqualified();
    if (trivialMove) { *chosen = nullptr; return std::string(); }
    if (!moves && templateDeduces(key, argTypes)) return "a class member's mem-initialiser from an xvalue a constructor template deduces for";
    *chosen = nullptr;     // the compiler's trivial copy, as memberConstructor's bytes from a reference to the class
    if (p_.classes_.copyConstructorOf(mc) == nullptr && mv == nullptr) return std::string();
    // A candidate over another class converts the xvalue (derived-to-base or user-defined), ranked below the copy or move's
    // identity binding ([over.ics.rank]/2, /3.2) - so it is no candidate here, and the choice below must be that identity.
    std::vector<std::size_t> own;
    for (std::size_t k = 0; k < set->size(); k++) {
        const Signature &g = p_.lookup_.functions_[(*set)[k]];
        const Type *q = g.params.size() == 1 ? g.params[0] : nullptr;
        const Type *c = q == nullptr ? nullptr : (q->isReference() ? q->referent() : q)->unqualified();
        if (c == nullptr || !c->isStructOrUnion() || c == mc->unqualified() ||
            (q->isReference() && !q->isRValueReference() && !q->referent()->isConst())) own.push_back((*set)[k]);
    }
    std::size_t best = 0;
    const std::string ranked = rankedBest(own, argTypes, "a class member's mem-initialiser from an xvalue", &best);
    if (!ranked.empty()) return ranked;
    const Signature &f = p_.lookup_.functions_[best];
    const Type *p = f.params.size() == 1 ? f.params[0] : nullptr;
    if (f.access != Access::Public || f.deleted || f.fromTemplate || p_.overload_.leastArguments(f) != f.params.size() || p == nullptr || !p->isReference() ||
        p->referent()->unqualified() != mc || !(p->isRValueReference() || p->referent()->isConst()))
        return "a class member's mem-initialiser from an xvalue by a constructor not public, with defaults, or other than its move or copy";
    *chosen = &f;
    return std::string();
}

// `C(c)` for a const lvalue `c` of C: C's written `C(const C &)`, whose identity binding no template betters and a tie leaves
// to it ([over.ics.rank]/3.2.6, [over.match.best]/1.6) - chosen with no template's trial. Null where there is none such.
const Parser::Signature *Templates::constCopy(const Type *cls, const std::vector<const Type *> &argTypes) const {
    const Type *a = argTypes.size() == 1 ? argTypes[0] : nullptr;
    if (a == nullptr || !a->isReference() || a->isRValueReference() || !a->referent()->isConst() || a->referent()->unqualified() != cls) return nullptr;
    const Signature *cc = p_.classes_.copyConstructorOf(cls);
    const Type *p = cc != nullptr && cc->params.size() == 1 ? cc->params[0] : nullptr;
    if (p == nullptr || !p->isReference() || p->isRValueReference() || !p->referent()->isConst() || p->referent()->unqualified() != cls ||
        cc->access != Access::Public || cc->deleted || cc->fromTemplate || cc->variadic)
        return nullptr;
    return cc;
}

// A constructor template of `key` that deduces from the arguments is the replay's candidate, which the read does not rank yet.
bool Templates::templateDeduces(const std::string &key, const std::vector<const Type *> &argTypes) {
    const std::map<std::string, std::vector<TemplateDecl> >::const_iterator mt = memberTemplates_.find(key);
    for (std::size_t k = 0; mt != memberTemplates_.end() && k < mt->second.size(); k++) {
        std::vector<const Type *> binding;
        std::vector<long long> values;
        Packs packs;
        std::string ignored;
        if (deducesUnderClass(mt->second[k], argTypes, &binding, &values, &packs, &ignored)) return true;
    }
    return false;
}

// The replay's records of what builds a body's members (not the keys of a base, `^`, `~` or `$`) held against the read's, one for one.
std::string Templates::builtApart(const std::string &symbol, const Built &own) const {
    const std::string head = symbol + "|";
    std::size_t seen = 0;
    for (std::map<std::string, Parser::MemberBuilt>::const_iterator i = p_.memberBuilt_.lower_bound(head);
         i != p_.memberBuilt_.end() && i->first.compare(0, head.size(), head) == 0; ++i) {
        const char c = i->first.size() > head.size() ? i->first[head.size()] : '^';
        if (c == '^' || c == '~' || c == '$') continue;
        const std::string member = i->first.substr(head.size(), i->first.rfind('|') - head.size());
        std::size_t q = 0;
        while (q < own.size() && own[q].first != i->first) q++;
        if (q == own.size()) return "member '" + member + "' built by a constructor the read records none of";
        if (own[q].second.symbol != i->second.symbol || own[q].second.signature != i->second.signature || own[q].second.defaulted != i->second.defaulted ||
            own[q].second.zeroed != i->second.zeroed)
            return "member '" + member + "' built by a constructor other than the replay's";
        seen++;
    }
    std::size_t members = 0;     // R5-m step 8: a base's `^B` and `~B` (basesBuilt) held against the replay's as they are
    for (std::size_t q = 0; q < own.size(); q++) {
        const char c = own[q].first.size() > head.size() ? own[q].first[head.size()] : '^';
        if (c != '^' && c != '~') { members++; continue; }
        const std::map<std::string, Parser::MemberBuilt>::const_iterator r = p_.memberBuilt_.find(own[q].first);
        if (r == p_.memberBuilt_.end() || r->second.symbol != own[q].second.symbol || r->second.signature != own[q].second.signature || r->second.defaulted)
            return "base " + own[q].first.substr(head.size()) + " built or destroyed by a function other than the replay's";
    }
    return seen == members ? std::string() : "a member built by a constructor the replay records none of";
}

// A covered member's display name under its class's whole name; a constructor's or destructor's C2 or D2 alias on Itanium, as the
// replay's definition path names it (a covered class has no base, so no virtual base splits it).
void Templates::memberNamed(const PendingBody &body, Function *g) const {
    const Type *const cls = p_.lookup_.findTypedef(body.tag);
    if (cls != nullptr) g->setDisplayName(Type::displaySpelling(cls->displayTag() + "::" + g->name()));
    if (cls == nullptr || p_.target_.microsoftNames() || body.which >= p_.lookup_.functions_.size()) return;
    std::string alias, why;
    if (body.key == Parser::destructorKey(body.tag)) itaniumDestructorName(body.tag, cls, false, &alias);
    else if (body.key == Parser::constructorKey(body.tag)) {
        const std::map<std::string, std::string>::const_iterator c2 = p_.constructorC2_.find(g->symbol());
        if (c2 != p_.constructorC2_.end()) alias = c2->second;
        else itaniumConstructorName(body.tag, cls, p_.types_.functionType(p_.types_.get(Kind::Void), p_.lookup_.functions_[body.which].params, false), false, &alias, &why);
    }
    if (!alias.empty()) g->setAlias(alias);
}

std::string Templates::builtReport() const {
    std::string out;
    for (std::map<std::string, int>::const_iterator i = builtCensus_.begin(); i != builtCensus_.end(); ++i)
        out += "-check=templates built (" + std::to_string(i->second) + "): " + i->first + "\n";
    for (std::map<std::string, int>::const_iterator i = replayCensus_.begin(); i != replayCensus_.end(); ++i)
        out += "-check=templates replay (" + std::to_string(i->second) + "): " + i->first + "\n";
    // The measure under -templates=subst: a line a class specialization, then the sum - made + replayed = total, each tag once.
    if (!substitute_) return out;
    long made = 0;
    for (std::map<std::string, std::string>::const_iterator i = specializationCensus_.begin(); i != specializationCensus_.end(); ++i) {
        out += "-check=templates specialization: " + i->second + " | " + i->first + "\n";
        made += i->second.compare(0, 4, "made") == 0 ? 1 : 0;
    }
    const long total = static_cast<long>(specializationCensus_.size());
    out += "-check=templates specializations: total=" + std::to_string(total) + " made=" + std::to_string(made) + " replayed=" +
           std::to_string(total - made) + " again=" + std::to_string(specializationAgain_) + "\n";
    // M8.4's measure (slice 4a): every door's fallback by why, then the unit's one sum; a body door's is its count less those made.
    long defaults = 0;
    for (std::map<std::string, long>::const_iterator i = fallbackCensus_.begin(); i != fallbackCensus_.end(); ++i) {
        out += "-check=templates falling back (" + std::to_string(i->second) + "): " + i->first + "\n";
        defaults += i->first.compare(0, 9, "default: ") == 0 ? i->second : 0;
    }
    for (std::map<std::string, long>::const_iterator i = defaultReport_.begin(); i != defaultReport_.end(); ++i)
        out += "-check=templates default (" + std::to_string(i->second) + "): " + i->first + "\n";
    for (std::map<std::string, long>::const_iterator i = valueReport_.begin(); i != valueReport_.end(); ++i)
        out += "-check=templates value trial (" + std::to_string(i->second) + "): " + i->first + "\n";
    for (std::map<std::string, long>::const_iterator i = sfinaeReport_.begin(); i != sfinaeReport_.end(); ++i)
        out += "-check=templates sfinae trial (" + std::to_string(i->second) + "): " + i->first + "\n";
    const std::map<std::string, int>::const_iterator fm = replayCensus_.find("substituted with no replay"),
                                                     mm = replayCensus_.find("member: substituted with no replay");
    const long parts[] = { total - made, census_[FunctionBody] - (fm != replayCensus_.end() ? fm->second : 0),
                           census_[MemberBody] - (mm != replayCensus_.end() ? mm->second : 0), census_[MemberTemplate], census_[SfinaeTrial],
                           census_[ConstexprAhead], census_[AliasId], defaults };
    static const char *const partNames[] = { "classes", "functions", "members", "member-templates", "sfinae-trials", "constexpr-ahead",
                                             "aliases", "defaults" };
    std::string sum;
    long all = 0;
    for (std::size_t i = 0; i < sizeof parts / sizeof parts[0]; i++) all += parts[i], sum += std::string(" ") + partNames[i] + "=" + std::to_string(parts[i]);
    out += "-check=templates falling back=" + std::to_string(all) + sum + "\n";
    for (std::map<std::string, long>::const_iterator i = bodyKinds.begin(); i != bodyKinds.end(); ++i) {     // R5-a
        const std::string::size_type bar = i->first.find('|');
        out += "-check=templates body " + i->first.substr(0, bar) + " (" + std::to_string(i->second) + "): " + i->first.substr(bar + 1) + "\n";
    }
    for (std::map<std::string, int>::const_iterator i = templatesCensus_.begin(); i != templatesCensus_.end(); ++i)     // R3 3R-h
        out += "-check=templates member template (" + std::to_string(i->second) + "): " + i->first + "\n";
    // R0's measure (D5, D7): the unit's re-entries under a binding by kind, their sum, and each template re-entered by site.
    long reads = 0, insts = 0, binds = 0;
    for (std::map<std::string, long>::const_iterator i = reentries_.begin(); i != reentries_.end(); ++i) {
        out += "-check=templates reentry (" + std::to_string(i->second) + "): " + i->first + "\n";
        if (i->first.compare(0, 5, "read ") == 0) reads += i->second;
        else insts += i->second;
        binds += i->first.size() > 6 && i->first.compare(i->first.size() - 6, 6, ": bind") == 0 ? i->second : 0;
    }
    out += "-check=templates reentries=" + std::to_string(reads + insts) + " read=" + std::to_string(reads) + " instantiation=" +
           std::to_string(insts) + " binds=" + std::to_string(binds) + " jumps=" + std::to_string(reads + insts - binds) + "\n";
    out += "-check=templates static record asked=" + std::to_string(staticAsked_) + " disagree=" + std::to_string(staticDisagree_) +
           " absent=" + std::to_string(staticAbsent_) + " unfolded=" + std::to_string(staticUnfolded_) + "\n";     // R3 3R-d's census
    out += "-check=templates static before asked=" + std::to_string(beforeAsked_) + " unfolded=" + std::to_string(beforeUnfolded_) + "\n";
    out += "-check=templates static constexpr typed=" + std::to_string(typedDefined_) + " ast=" + std::to_string(astDefined_) +
           " compared=" + std::to_string(typedCompared_) + " disagree=" + std::to_string(typedDisagree_) + "\n";     // the typed fold's reach
    for (std::map<std::string, std::size_t>::const_iterator i = staticWhy_.begin(); i != staticWhy_.end(); ++i)
        out += "-check=templates static " + std::string(i->first[0] == '~' ? "disagree (" : "unfolded (") + std::to_string(i->second) + "): " +
               i->first.substr(i->first[0] == '~' ? 11 : 0) + "\n";
    std::size_t tdUncarried = 0;     // R3 3R-f's census: the typedefs declared from their records at their place
    for (std::map<std::string, std::size_t>::const_iterator i = typedefWhy_.begin(); i != typedefWhy_.end(); ++i) {
        tdUncarried += i->second;
        out += "-check=templates typedef record (" + std::to_string(i->second) + "): " + i->first + "\n";
    }
    out += "-check=templates typedef record asked=" + std::to_string(typedefAsked_) + " uncarried=" + std::to_string(tdUncarried) + "\n";
    for (std::map<std::string, std::size_t>::const_iterator i = enumWhy_.begin(); i != enumWhy_.end(); ++i)     // R3 3R-e's
        out += "-check=templates enumerator record (" + std::to_string(i->second) + "): unfolded: " + i->first + "\n";
    if (enumAsked_ != 0) out += "-check=templates enumerator record (" + std::to_string(enumAsked_) + "): asked\n";
    for (std::map<std::size_t, std::set<std::string> >::const_iterator i = reenteredAt_.begin(); i != reenteredAt_.end(); ++i) {
        const std::string where = p_.src_.where(i->first);
        for (const std::string &door : i->second)
            out += "-check=templates reentered at: " + where.substr(0, where.rfind(':')) + " | " + door + "\n";
    }
    return out;
}

// `[const] X Tag<P..>::n [N] [= init];`: X one name the class door's member type answers; init literals, operators,
// `sizeof` and the class's own parameter names, read under the binding the class door made.
std::string Templates::staticDataShape(const Specialization &sp, const TemplateDecl::OutOfLine &o, const std::string &tag,
                                       std::size_t *declEnd) const {
    const Type *owner = p_.lookup_.findTypedef(tag);
    const Type::StaticMember *sm = owner != nullptr && o.nested.empty() ? owner->findStaticMember(o.member) : nullptr;
    if (sm == nullptr || sm->isThreadLocal || sm->type->isReference() || p_.inClassConstexprStatics_.count(sm->symbol) != 0)
        return "a static member that is nested, constexpr, a reference or thread-local";
    const Type *cls = sm->type;
    while (cls->isArray()) cls = cls->pointee();
    if (cls->isStructOrUnion() && (cls->tag().empty() || p_.hasConstructors(cls->tag()))) return "a static member of a class with constructors";
    const std::vector<Token> &tk = p_.tokens_;
    std::size_t i = o.start;
    const bool wantConst = i < tk.size() && tk[i].is("const");
    if (wantConst) i++;
    if (i + 2 >= tk.size() || (tk[i].kind != TokenKind::Ident && tk[i].kind != TokenKind::Keyword)) return "a written type";
    const std::size_t typeAt = i;
    const std::string written = tk[i].text;
    const bool star = !wantConst && tk[i + 1].is("*");
    i += star ? 2 : 1;
    if (!tk[i].is(sp.name.c_str()) || !tk[i + 1].is("<")) return "a written type of more than one name";
    std::vector<std::string> args;
    for (i += 2; i + 1 < tk.size() && tk[i].kind == TokenKind::Ident; i += 2) {
        args.push_back(tk[i].text);
        if (!tk[i + 1].is(",")) break;
    }
    if (i + 4 >= tk.size() || tk[i].kind != TokenKind::Ident || !tk[i + 1].is(">") || !tk[i + 2].is("::") || !tk[i + 3].is(o.member.c_str()) ||
        args.size() != sp.binding.size())
        return "a qualifier other than the template's own parameters";
    i += 4;
    const Type *base = sm->type;
    if (base->isArray()) {
        if (!tk[i].is("[") || tk[i + 1].kind != TokenKind::Num || tk[i + 1].value != base->length() || !tk[i + 2].is("]"))
            return "an array's bound";
        base = base->pointee();
        i += 3;
    }
    if (star && !base->isPointer()) return "a written type";
    if (star) base = base->pointee();
    if (base->isConst() != wantConst) return "a written type";
    base = base->unqualified();
    bool same = false, ownNames = true;
    for (std::size_t a = 0; a < args.size(); a++) {
        if (args[a] == written && sp.params[a].type == nullptr && !sp.params[a].isPack) same = sp.binding[a] == base;
        ownNames = ownNames && args[a] == sp.params[a].name && !sp.params[a].isPack && !sp.params[a].isTemplate;
    }
    if (std::find(args.begin(), args.end(), written) == args.end())
        same = tk[typeAt].kind == TokenKind::Keyword ? base->describe() == written
                                                      : p_.lookup_.findTypedef(written) == base;
    if (!same || base->isConst()) return "a written type";
    *declEnd = i;
    if (tk[i].is(";")) return std::string();
    if (!tk[i].is("=")) return "an initialiser that is not `= ...`";
    for (std::size_t j = i + 1; j < tk.size(); j++) {
        if (tk[j].is(";")) return j > i + 1 ? std::string() : "an initialiser";
        const bool named = tk[j].kind == TokenKind::Ident && std::find(args.begin(), args.end(), tk[j].text) != args.end();
        if (named && (!ownNames || cls->isStructOrUnion())) return "an initialiser naming a parameter the class names otherwise";
        if (tk[j].kind != TokenKind::Num && !named && !tk[j].is("sizeof") && !tk[j].is("{") && !tk[j].is("}") && !tk[j].is(",") &&
            !tk[j].is("-") && !tk[j].is("+") && !tk[j].is("*") && !tk[j].is("(") && !tk[j].is(")"))
            return "an initialiser that names something";
    }
    return "an initialiser";
}

// What a made static data definition holds apart from the replay's, "" if nothing.
static std::string dataApart(const Global &replay, const Global &made) {
    if (replay.symbol != made.symbol || replay.name != made.name) return "its symbol or name";
    if (replay.type != made.type || replay.isConst != made.isConst || replay.isInline != made.isInline || replay.isStatic != made.isStatic)
        return "its type or linkage";
    if (replay.hasInit != made.hasInit || replay.init.size() != made.init.size()) return "its initialiser's shape";
    for (std::size_t k = 0; k < made.init.size(); k++)
        if (replay.init[k].offset != made.init[k].offset || replay.init[k].size != made.init[k].size ||
            replay.init[k].value != made.init[k].value || replay.init[k].symbol != made.init[k].symbol)
            return "its initialiser's piece " + std::to_string(k);
    return std::string();
}

void Templates::instantiatePending() {
    for (bool again = true; again; ) {
        again = false;
        for (std::size_t i = 0; i < specializations_.size(); i++) {
            if (specializations_[i].emitted) continue;
            // **Made where it was asked for, defined only where it was chosen** -
            // deduction instantiates a candidate before it can rank one, and an
            // ordinary function may win. A body skipped now may be wanted later.
            std::vector<Parser::PendingBody> now;
            std::vector<std::size_t> outsideNow;
            if (specializations_[i].isClass) {
                std::vector<Parser::PendingBody> later;
                for (std::size_t b = 0; b < specializations_[i].bodies.size(); b++) {
                    const Parser::PendingBody &body = specializations_[i].bodies[b];
                    // **This overload, not this name.** Every constructor of
                    // a class shares one key, so asking the key replays them
                    // all as soon as any is called.
                    const bool wanted =
                        body.which != Parser::PendingBody::npos() &&
                        body.which < p_.lookup_.functions_.size()
                            ? p_.lookup_.functions_[body.which].used
                            : memberIsUsed(body.key);
                    (wanted ? now : later).push_back(body);
                }
                specializations_[i].bodies = later;

                // **Looked up fresh, because the list can still be growing.** An
                // out-of-line definition may be written further down the file than
                // the use that asked for the class.
                const TemplateDecl &d = templates_[specializations_[i].name];
                std::vector<bool> &done = specializations_[i].outsideDone;
                done.resize(d.outOfLine.size(), false);
                std::vector<Parser::PendingBody> plain;
                for (std::size_t k = 0; k < d.outOfLine.size(); k++) {
                    if (done[k] || specializations_[i].fromPartial) continue;
                    const TemplateDecl::OutOfLine &o = d.outOfLine[k];
                    if (o.memberTemplate) { done[k] = true; continue; }     // defined into its member template's record
                    // The class the member is in: the specialization, or a class nested in it.
                    const std::string tag = specializations_[i].key + (o.nested.empty() ? "" : "::" + o.nested);
                    if (o.constructor || o.destructor) {
                        if (!memberIsUsed(o.constructor ? Parser::constructorKey(tag) : Parser::destructorKey(tag))) continue;
                        done[k] = true;
                        Parser::PendingBody b;
                        b.tag = tag; b.start = o.start; b.local = o.member;
                        b.key = o.constructor ? Parser::constructorKey(tag) : Parser::destructorKey(tag);
                        b.which = Parser::PendingBody::npos();
                        now.push_back(b);
                        continue;
                    }
                    // **A static data member is defined only where an evaluated
                    // expression named it**, [temp.inst]/3, as clang emits it.
                    if (d.outOfLine[k].isData) {
                        const Type *spec = p_.lookup_.findTypedef(tag);
                        const Type::StaticMember *sm =
                            spec != nullptr ? spec->findStaticMember(d.outOfLine[k].member)
                                            : nullptr;
                        if (sm != nullptr && !p_.usedStaticMembers_.count(sm->symbol)) continue;
                    } else if (!memberIsUsed(tag + "::" + d.outOfLine[k].member)) continue;
                    done[k] = true;
                    // One the read bound to its class's read is held as an inline one is, by its own overload.
                    Parser::PendingBody b;
                    b.tag = tag; b.start = o.start; b.key = tag + "::" + o.member;
                    b.which = Parser::PendingBody::npos();
                    if (!d.outOfLine[k].isData) plain.push_back(b);
                    outsideNow.push_back(k);
                }
                // Each out-of-line body its overload, asked of a copy: a covered map may read again and grow the list.
                if (substitute_ && !readOutSymbol_.empty()) {
                    const Parser::Specialization asked = specializations_[i];
                    for (Parser::PendingBody &b : now)
                        if (b.which == Parser::PendingBody::npos()) b.which = outOfLineWhich(asked, b.start, b.tag, b.key);
                    for (Parser::PendingBody &b : plain) b.which = outOfLineWhich(asked, b.start, b.tag, b.key);
                }
                // Every function or none, so the bodies keep the order they replay in; a static data member's definition replays after them.
                bool bound = !plain.empty();
                for (const Parser::PendingBody &b : plain) bound = bound && b.which != Parser::PendingBody::npos();
                std::vector<std::size_t> dataOnly;
                for (std::size_t k = 0; bound && k < outsideNow.size(); k++)
                    if (d.outOfLine[outsideNow[k]].isData) dataOnly.push_back(outsideNow[k]);
                if (bound) now.insert(now.end(), plain.begin(), plain.end()), outsideNow.swap(dataOnly);
                if (now.empty() && outsideNow.empty()) continue;
            } else {
                const std::vector<std::size_t> *had =
                    p_.lookup_.overloadsOf(specializations_[i].key);
                if (had == nullptr || !p_.lookup_.functions_[(*had)[0]].used) continue;
                specializations_[i].emitted = true;
            }
            again = true;
            Trials asked;     // R5-d step 3: this body's requested trials, held for its replay (trialAgain)
            struct AskedBack { Templates *t; Trials *was; ~AskedBack() { t->asked_ = was; } } askedBack = { this, asked_ };
            asked_ = &asked;
            // M8.2: a function specialization built from its template's body read at the declaration, under its binding.
            std::string unmade;     // why the function door replays this body, said where the replay is counted
            if (!specializations_[i].isClass && substitute_) {
                std::string why;
                Binding b;
                for (std::size_t q = 0; q < specializations_[i].binding.size(); q++) b.types.push_back(TypeTable::id(specializations_[i].binding[q]));
                b.values = specializations_[i].values;
                if (instantiate(i, b, &why)) { count(BySubstitution); continue; }
                substCensus_[why]++;
                if (why.compare(0, 8, "covered:") != 0) {
                    unmade = why;
                    if (readBody_.count(specializations_[i].start) != 0) bodyHolds(p_.syntaxTree_, readBody_.at(specializations_[i].start), "function", why);
                    else bodyKinds["unread|function"]++;
                }
            }
            std::map<std::size_t, std::vector<FrameEvent> > memberFrames;     // a covered member body's replayed steps, by its start
            std::map<std::size_t, std::size_t> madeData;     // cx-m86p: a data definition made, by its outOfLine index: its declarator's end
            std::map<std::size_t, long long> madeValue;     // cx-m86q: of those, an initialiser folded from the pattern's read
            const std::map<std::string, Substituted>::const_iterator c = coveredClass_.find(specializations_[i].key);
            if (specializations_[i].isClass && substitute_) {
                for (std::size_t b = 0; b < now.size(); b++) {
                    Bound made;
                    const std::string why = c == coveredClass_.end() ? "replayed: its class replayed: " + classWhy(specializations_[i].key)
                                          : memberShape(specializations_[i], now[b], coveredFor(specializations_[i], c->second), &made);
                    memberCensus_[why]++;
                    if (why.compare(0, 8, "covered:") != 0) {
                        if (!checkBodies_) replayCensus_["member: " + why]++;     // cx-m86d: said where the replay is counted
                        if (checkBodies_ && readBody_.count(now[b].start) != 0)     // m8r5e62: by the read body's site
                            splitCensus_["member: " + why + " @ " + p_.src_.where(p_.syntaxTree_.node(readBody_.at(now[b].start)).loc)]++;
                        if (readBody_.count(now[b].start) != 0) bodyHolds(p_.syntaxTree_, readBody_.at(now[b].start), "member", why);
                        else bodyKinds["unread|member"]++;
                        continue;
                    }
                    bound_[p_.lookup_.functions_[now[b].which].symbol] = made;     // Typer::typeBody
                    // Step 2: made from the read at its place in the batch (madeMember); the replay beside it only under -check=templates.
                    if (checkBodies_) memberFrames[now[b].start], replayCensus_["member: beside a replay, under -check=templates"]++;
                    else memberMade_[now[b].start] = std::make_pair(p_.lookup_.functions_[now[b].which].symbol, made.s);
                }
                for (std::size_t k = 0; k < outsideNow.size(); k++) {
                    const TemplateDecl::OutOfLine &o = templates_[specializations_[i].name].outOfLine[outsideNow[k]];
                    std::size_t declEnd = 0;
                    if (!o.isData || !staticDataShape(specializations_[i], o, specializations_[i].key, &declEnd).empty()) continue;
                    madeData[outsideNow[k]] = declEnd;
                    // cx-m86q: an `int` whose `= v` the pattern read, folded under the class door's values, defined from the fold.
                    const Type *t = p_.lookup_.findTypedef(specializations_[i].key)->findStaticMember(o.member)->type;
                    long long v = 0;
                    if (o.init != nullptr && t->unqualified() == p_.types_.intType() && foldArg(o.init, specializations_[i].values, &v))
                        madeValue[outsideNow[k]] = v;
                }
                if (!madeValue.empty()) memberCensus_["covered: a static data member's initialiser folded from the pattern's read"] += static_cast<int>(madeValue.size());
                const int dataMade = static_cast<int>(madeData.size()), outsideReplayed = static_cast<int>(outsideNow.size()) - dataMade;
                if (dataMade != 0) memberCensus_["covered: a static data member's definition from the class door"] += dataMade;
                if (dataMade != 0) replayCensus_[checkBodies_ ? "member: beside a replay, under -check=templates" : "member: substituted with no replay"] += dataMade;
                if (outsideReplayed != 0) memberCensus_["replayed: a member defined out of line"] += outsideReplayed;
                if (outsideReplayed != 0 && !checkBodies_) replayCensus_["member: replayed: a member defined out of line"] += outsideReplayed;
            }

            // Copied, not held by reference: replaying may append to the
            // vector and move it.
            const Parser::Specialization sp = specializations_[i];
            TemplateDecl decl = templates_[sp.name];

            std::vector<Shadow> undo;
            const DoorAt bodyDoor(this, sp.isClass ? "member body" : "function body");
            bindTemplateParameters(sp.params, sp.binding, sp.values, sp.packs, &undo);
            const std::string wasKey = p_.instantiationKey_;
            const std::string wasOf = p_.instantiationOf_;
            const std::string wasDisplay = p_.instantiationDisplay_;
            p_.instantiationKey_ = sp.isClass ? std::string() : sp.key;
            p_.instantiationOf_ = sp.isClass ? std::string() : sp.name;
            p_.instantiationDisplay_ = sp.isClass ? std::string() : sp.display;
            // What this body asks for is one deeper than it - and a specialization appended
            // while this round runs is replayed in this same round, so a chain that never
            // settles is one round long; the depth, not the round, is what bounds it.
            const int wasDepth = p_.instantiationDepth_;
            p_.instantiationDepth_ = sp.depth;

            const std::size_t resume = p_.at_;
            // **An instantiated definition has vague linkage** - [basic.link] and [temp.spec]: the
            // same specialization may be produced by every translation unit that uses it, and the
            // linker folds the copies rather than rejecting them.
            const bool wasReplayingInline = p_.replayingInline_;
            p_.replayingInline_ = true;
            // Its bodies read names in the namespace it was declared in, wherever it is used from (m8r5e53: the global one too).
            const std::vector<std::string> wasStack = p_.namespaceStack_;
            p_.namespaceStack_ = Parser::namespacePathStack(decl.ns);
            const std::size_t bodiesFrom = p_.syntaxTree_.size();
            if (sp.isClass) {
                count(MemberBody, now.size() + outsideNow.size());
                // Its member functions, held here; inlineOwner_ gives the scope.
                struct FramesBack { Parser *p; std::map<std::size_t, std::vector<FrameEvent> > *was; ~FramesBack() { p->bodyFrames_ = was; } } framesBack = { &p_, p_.bodyFrames_ };
                p_.bodyFrames_ = memberFrames.empty() ? nullptr : &memberFrames;
                std::vector<std::pair<std::string, std::size_t> > seen, *const seenOuter = p_.usesSeen_;
                if (checkBodies_) p_.usesSeen_ = &seen;
                p_.replayInlineBodies(now);
                p_.usesSeen_ = seenOuter;
                p_.bodyFrames_ = framesBack.was;
                membersSeen_ = &seen;
                for (std::size_t b = 0; b < now.size(); b++)
                    if (memberFrames.count(now[b].start) != 0) memberFrame(now[b], coveredFor(sp, c->second), memberFrames[now[b].start]);
                membersSeen_ = nullptr;
                // And the ones written outside it, which need no owner: the
                // tokens say `Box<T>::get`, so with T bound the ordinary
                // member-definition path reads the qualifier itself.
                for (std::size_t k = 0; k < outsideNow.size(); k++) {
                    const TemplateDecl::OutOfLine &o = templates_[sp.name].outOfLine[outsideNow[k]];
                    // A data definition made: the class door's member type, defined by the path a replay reaches.
                    if (madeData.count(outsideNow[k]) != 0) {
                        const Type::StaticMember *sm = p_.lookup_.findTypedef(sp.key)->findStaticMember(o.member);
                        std::vector<Global> &globals = p_.current_->module.data.globals;
                        Global replayed;     // -check=templates: the replay's definition, taken out and held against the made one
                        if (checkBodies_) {
                            p_.at_ = o.start;
                            reentered("jump: a member defined out of line");
                            p_.topLevel(*p_.current_);
                            for (std::size_t g = globals.size(); g-- > 0; )
                                if (globals[g].symbol == sm->symbol) { replayed = globals[g]; globals.erase(globals.begin() + static_cast<std::ptrdiff_t>(g)); break; }
                        }
                        Parser::Declared declared(o.member, sm->type, p_.tokens_[o.start].pos, 0, sp.key);
                        p_.at_ = madeData[outsideNow[k]];
                        const std::map<std::size_t, long long>::const_iterator folded = madeValue.find(outsideNow[k]);
                        p_.defineStaticMember(declared, *p_.current_, false, folded != madeValue.end() ? &folded->second : nullptr);
                        if (checkBodies_) {
                            const std::string apart = dataApart(replayed, globals.back());
                            memberCensus_[apart.empty() ? "checked: a static data member's definition, equal to the replay's"
                                                        : "checked: a static data member's definition, apart: " + apart]++;
                            if (!apart.empty()) builtFailed_.push_back(sp.key + "::" + o.member + ": a made data definition apart from the replay's: " + apart);
                        }
                        continue;
                    }
                    p_.at_ = o.start;
                    reentered("jump: a member defined out of line");
                    p_.topLevel(*p_.current_);
                }
            } else {
                count(FunctionBody);
                p_.at_ = sp.start;
                // Slice 2c, step 1: a covered body's frame laid from its read's steps, held against the one this replay lays.
                const std::map<std::string, Bound>::const_iterator bound = substitute_ ? bound_.find(sp.symbol) : bound_.end();
                std::vector<FrameEvent> replayed;
                struct LogBack { Parser *p; std::vector<FrameEvent> *was; ~LogBack() { p->frameLog_ = was; } } logBack = { &p_, p_.frameLog_ };
                if (bound != bound_.end()) p_.frameLog_ = &replayed;
                const int startAlign = p_.frameAlign_;
                const std::map<std::string, int>::const_iterator had = p_.frameAligns_.find(sp.symbol);
                const int alignHad = had != p_.frameAligns_.end() ? had->second : 0;
                std::vector<std::string> held;     // R5 (m8r5e41): a held body its const fold calls, made first, as madeMember makes it
                if (bound != bound_.end()) foldsHeld(sp.symbol, &held);
                for (std::size_t h = 0; h < held.size(); h++)
                    if (p_.constant_.instantiateForConstant(held[h], false)) replayCensus_["a held callee the fold makes ahead, made before its caller"]++;
                // What the replay does to the unit beyond its function, which a body made from the read must do alike.
                const std::size_t fnsHad = p_.current_->functions.size(), declsHad = p_.lookup_.functions_.size();
                const std::size_t specsHad = specializations_.size(), reseatsHad = reseated_, rootsHad = p_.definedBodies_.size();
                // Step 2's end: a covered body is the read's own, trusted; the replay runs beside it only under -check=templates.
                std::string skip = "beside a replay, under -check=templates";
                if (bound != bound_.end() && !checkBodies_ && madeWithoutReplay(sp, bound->second.s, startAlign, alignHad, &skip)) {
                    replayCensus_["substituted with no replay"]++;
                    p_.frameLog_ = logBack.was;
                } else {
                    if (bound != bound_.end()) replayCensus_[checkBodies_ ? skip : "replayed: " + skip]++;
                    else if (!unmade.empty() && !checkBodies_) replayCensus_[unmade]++;
                    reentered("jump: a function body");
                    std::vector<std::pair<std::string, std::size_t> > seen, *const seenOuter = p_.usesSeen_;
                    if (bound != bound_.end() && checkBodies_) p_.usesSeen_ = &seen;
                    p_.topLevel(*p_.current_);
                    p_.usesSeen_ = seenOuter;
                    p_.frameLog_ = logBack.was;
                    if (bound != bound_.end() && checkBodies_)
                        constantsHeld(sp.symbol, p_.definedBodies_.size() == rootsHad + 1 ? p_.definedBodies_.back() : syntax::NodeId(), readAt(sp));
                    if (bound != bound_.end()) {
                        const Parser::MadeBuilding building(p_);
                        int raised = 0;
                        std::vector<int> laid;
                        frameReturns_ = instanceReturns(sp.symbol);
                        std::string apart = layFrame(readFrames_[readAt(sp)], replayed, bound->second.s, startAlign, &raised, &laid, &bound->second);
                        frameReturns_ = nullptr;
                        const std::map<std::string, int>::const_iterator has = p_.frameAligns_.find(sp.symbol);
                        const int alignHas = has != p_.frameAligns_.end() ? has->second : 0;
                        if (apart.empty() && std::max(alignHad, raised) != alignHas) apart = "the frame's alignment";
                        if (apart.empty() && std::max(startAlign, raised) != p_.frameAlign_) apart = "the alignment the next frame starts at";
                        frameCensus_[apart.empty() ? "equal" : "differ: " + apart]++;
                        if (!apart.empty()) frameCensus_[bodyNamed(sp.start, sp.symbol)]++;
                        const std::vector<Function> &made = p_.current_->functions;
                        std::size_t at = made.size();
                        while (apart.empty() && at-- > 0 && made[at].symbol() != sp.symbol) {}
                        std::vector<Function> own;
                        const std::string fromRead = apart.empty() && at < made.size() ? madeFromRead(sp, bound->second.s, readFrames_[readAt(sp)], laid, &own) : std::string();
                        if (apart.empty() && at < made.size() && guardLaid_ && fromRead.empty()) own.back().setHasLandingPads(true);
                        if (apart.empty() && at < made.size()) {
                            const std::string shell = shellApart(own.back(), made[at]);
                            shellCensus_[shell.empty() ? "equal" : "differ: " + shell]++;
                            std::string side = !shell.empty() ? "its shell" : !fromRead.empty() ? "replayed: " + fromRead : madeApart(own.back(), made[at]);
                            if (side.empty() && (at != fnsHad || made.size() != fnsHad + 1)) side = "the functions it pushed";
                            if (side.empty() && (specializations_.size() - (reseated_ - reseatsHad) != specsHad || p_.lookup_.functions_.size() != declsHad))
                                side = "a declaration or specialization it made";
                            for (std::size_t q = 0; side.empty() && q < p_.lookup_.functions_.size(); q++)
                                if (p_.lookup_.functions_[q].symbol == sp.symbol && !p_.lookup_.functions_[q].defined) side = "a declaration left undefined";
                            if (side.empty() && !p_.discardableInline_.count(sp.symbol)) side = "its inline definition kept";
                            if (side.empty() && p_.constant_.constexprFns_.count(sp.symbol)) side = "a constexpr function";
                            if (side.empty() && (p_.definedBodies_.size() != rootsHad + 1 || p_.syntaxFunctions_.find(p_.definedBodies_.back().v) == p_.syntaxFunctions_.end() ||
                                               p_.syntaxFunctions_.find(p_.definedBodies_.back().v)->second != sp.symbol)) side = "its body's root";
                            if (side.empty()) usesApart(sp.symbol, seen, placeAt(sp.start), "");
                            madeCensus_[side.empty() ? "equal" : "differ: " + side]++;
                            if (!side.empty() && p_.lookup_.functions_.size() != declsHad)     // m8r5e65: which body, and what it declared
                                madeCensus_[bodyNamed(sp.start, sp.symbol) + " declared " + p_.lookup_.functions_.back().symbol]++;
                        }
                    }
                }
            }
            holdBodies(bodiesFrom);
            p_.namespaceStack_ = wasStack;
            p_.replayingInline_ = wasReplayingInline;
            p_.at_ = resume;

            p_.instantiationKey_ = wasKey;
            p_.instantiationOf_ = wasOf;
            p_.instantiationDisplay_ = wasDisplay;
            p_.instantiationDepth_ = wasDepth;
            unbindTemplateParameters(undo);
        }
    }
}

// **A chain of instantiations that never settles** - `f(T t) { return f(&t); }` asks for f<T *>, then f<T **> - is
// refused by name kMaxNesting bodies deep, like cl and clang; it ran 43 s to stack overflow (1.25 review, fix 5).
// Bodies replay after their asker, so a specialization carries its depth; deduction's trial lets "yet" errors out.
void Templates::refuseInstantiationDepth(const std::string &name, int depth, std::size_t pos) const {
    if (depth <= Parser::kMaxNesting) return;
    p_.src_.fail(pos, "'" + name + "' is being instantiated from inside its own instantiations more than " +
                   std::to_string(Parser::kMaxNesting) + " levels deep, and the chain has not ended yet - a "
                   "template that asks for a new specialization of itself each time, with an argument "
                   "that grows, never settles, and the compiler stops here rather than run out of memory");
}

bool Templates::mentionsDeduced(const Type *t) {
    if (t == nullptr) return false;
    if (t->kind() == Kind::Deduced) return true;
    if (t->unqualified() != t) return mentionsDeduced(t->unqualified());
    if (t->isPointer() || t->isArray()) return mentionsDeduced(t->pointee());
    if (t->isReference()) return mentionsDeduced(t->referent());
    return false;
}

// The declared type with `auto` replaced, keeping what surrounds it: `const auto &` as int is `const int &`.
const Type *Templates::substituteDeduced(const Type *t, const Type *with) {
    // The qualifier first: a `const auto` is a const copy of the deduced kind, and asking the kind
    // first answered `with` bare - `const auto e = i;` was an `int` that could be assigned to, and
    // `const auto &c = gc;` an `int &` that could not bind (1.27, 2026-10-21, review of 1.25, item 3).
    if (t->unqualified() != t)
        return p_.types_.withConst(substituteDeduced(t->unqualified(), with));
    if (t->kind() == Kind::Deduced) return with;
    if (t->isPointer()) return p_.types_.pointerTo(substituteDeduced(t->pointee(), with));
    if (t->isReference()) {
        const Type *r = substituteDeduced(t->referent(), with);
        if (r->isReference()) return t->isRValueReference() ? r : p_.types_.referenceTo(r->referent());
        return t->isRValueReference() ? p_.types_.rvalueReferenceTo(r) : p_.types_.referenceTo(r);
    }
    if (t->isArray())
        return p_.types_.arrayOf(substituteDeduced(t->pointee(), with), t->length());
    return t;
}

const Type *Templates::deduceAutoFrom(const Type *declared, const Type *from,
                                   const std::string &name, std::size_t pos) {
    std::vector<const Type *> binding(1, static_cast<const Type *>(nullptr));
    std::string why;
    if (!deduceOne(declared, from, &binding, nullptr, &why) || binding[0] == nullptr)
        p_.src_.fail(pos, "'" + name + "' is declared '" + declared->describe() +
                       "' and its initialiser is '" + from->describe() +
                       "', which does not fit: " + why);
    // **What `auto` itself came out as**, which is not the declarator's type:
    // `auto *p = &i` deduces `int` and declares `int *`.
    p_.lastDeducedAuto_ = binding[0];
    return substituteDeduced(declared, binding[0]);
}

// An lvalue argument travels to deduction as `U &`: an expression's type never carries
// its value category, and a forwarding reference is the one parameter that asks for it.
const Type *Templates::deductionArgType(const Expr &e) const {
    if (const Parser::OverloadArg *oa = p_.overloadArgOf(e))
        p_.src_.fail(oa->pos, "'" + oa->key + "' names " + std::to_string(oa->set.size()) +
                           " functions, and is passed where a template deduces from it - choosing "
                           "one there is not supported yet; initialise a pointer of the type wanted "
                           "and pass that");
    const Type *t = e.type();
    // A string literal is an lvalue, [expr.prim.literal]: `Args &&` deduces `const char (&)[N]` from one (M1).
    const bool literal = dynamic_cast<const StrLit *>(&e) != nullptr && t->isArray();
    if ((isLvalue(e) || literal) && !t->isReference() && !t->isFunction()) return p_.types_.referenceTo(t);
    return t;
}

// `T &&` with T a bare template parameter, or `auto &&` ([dcl.spec.auto]/7 deduces it the same way).
bool Templates::forwardingReference(const Type *pattern) {
    if (!pattern->isRValueReference()) return false;
    const Type *t = pattern->referent();
    return (t->kind() == Kind::TemplateParam || t->kind() == Kind::Deduced) && t->unqualified() == t;
}

// One parameter of the pattern against one argument's type. The pattern still has
// Kind::TemplateParam in it, so "does this position deduce anything" is a question
// about the type and not about a table: one reached here binds.
bool Templates::deduceOne(const Type *pattern, const Type *arg,
                       std::vector<const Type *> *binding,
                       std::vector<long long> *values,
                       std::string *why, Packs *packs, bool nested) const {
    // **Inside a template-id the argument is matched as it is** ([temp.deduct.type]/8): `It<C, V>` against
    // `It<S, const int>` deduces V as `const int`, `It<C, const V>` against it V as `int`. The call-argument rules
    // below (decay, cv dropped) made V `int`, and a map's const_iterator matched no template (1.10, 2026-10-20).
    if (nested) {
        if (pattern->kind() == Kind::TemplateParam || pattern->kind() == Kind::Deduced) {
            const std::size_t i = pattern->kind() == Kind::Deduced
                                      ? 0 : static_cast<std::size_t>(pattern->length());
            if ((*binding)[i] == nullptr) { (*binding)[i] = arg; return true; }
            if ((*binding)[i] != arg) {
                *why = "it is '" + (*binding)[i]->describe() + "' in one argument "
                       "and '" + arg->describe() + "' in another";
                return false;
            }
            return true;
        }
        if (pattern->unqualified() != pattern) {
            if (pattern->isConst() && !arg->isConst()) {
                *why = "'" + arg->describe() + "' is not const where '" +
                       pattern->describe() + "' is";
                return false;
            }
            return deduceOne(pattern->unqualified(), arg->unqualified(), binding, values, why, packs, true);
        }
    }
    // **[temp.deduct.call]/3: `T &&` given an lvalue of type U deduces T as `U &`**, and
    // [dcl.ref]/6 then collapses the parameter to `U &` when the declaration is re-read.
    if (!nested && forwardingReference(pattern) && arg->isReference() && !arg->isRValueReference()) {
        const Type *param = pattern->referent();
        const std::size_t i = param->kind() == Kind::Deduced ? 0 : static_cast<std::size_t>(param->length());
        const Type *deduced = p_.types_.referenceTo(arg->referent());
        if ((*binding)[i] == nullptr) { (*binding)[i] = deduced; return true; }
        if ((*binding)[i] != deduced) {
            *why = "it is '" + (*binding)[i]->describe() + "' in one argument "
                   "and '" + deduced->describe() + "' in another";
            return false;
        }
        return true;
    }
    // **A reference parameter looks *through* itself and keeps the argument's qualifier; everything else decays**:
    // `const T &` given an `int` deduces int. **For `T &` or `auto &` the argument's qualifiers are part of T**
    // ([temp.deduct.call]/3: `T &` given `const int` is T = `const int`; 1.27, review of 1.25, item 3).
    bool keepsQualifiers = false;
    if (nested) {
        // matched as it is - see the top
    } else if (pattern->isReference()) {
        pattern = pattern->referent();
        if (arg->isReference()) arg = arg->referent();
        if (pattern->unqualified() != pattern) {
            pattern = pattern->unqualified();
            arg = arg->unqualified();
            // [basic.type.qualifier]/5: an array's cv is its elements', so `const T &` given a `const char[3]` deduces `char[3]`
            if (arg->isArray() && arg->pointee()->unqualified() != arg->pointee())
                arg = p_.types_.arrayOf(arg->pointee()->unqualified(), arg->length());
        } else {
            keepsQualifiers = true;
        }
    } else {
        arg = p_.decayedArgument(arg);
        if (pattern->unqualified() != pattern) pattern = pattern->unqualified();
    }

    // Kind::Deduced is `auto`, and it is parameter zero of a deduction with
    // one parameter - which is what [dcl.spec.auto] says it is.
    if (pattern->kind() == Kind::TemplateParam ||
        pattern->kind() == Kind::Deduced) {
        const std::size_t i = pattern->kind() == Kind::Deduced
                                  ? 0
                                  : static_cast<std::size_t>(pattern->length());
        const Type *deduced = keepsQualifiers ? arg : arg->unqualified();
        if ((*binding)[i] == nullptr) { (*binding)[i] = deduced; return true; }
        if ((*binding)[i] != deduced) {
            *why = "it is '" + (*binding)[i]->describe() + "' in one argument "
                   "and '" + deduced->describe() + "' in another";
            return false;
        }
        return true;
    }

    // **`Holder<T>` against `Holder<int>`.** The two have to be the same
    // template before their arguments mean anything - `Holder<T>` deduces
    // nothing from a `Box<int>`.
    if (pattern->isSpecialization()) {
        int tt;
        // **[temp.deduct.type]/8's `TT<T>`**: a template template parameter deduces from the argument's own template, then the arguments pairwise.
        const bool viaParam = ttRefName(pattern->templateName(), &tt);
        if (!arg->isSpecialization() ||
            (!viaParam && arg->templateName() != pattern->templateName()) ||
            arg->templateArgs().size() != pattern->templateArgs().size()) {
            *why = "'" + arg->describe() + "' is not a '" +
                   (viaParam ? "template's specialization" : pattern->templateName()) + "'";
            return false;
        }
        if (viaParam) {
            const Type *deduced = templateOf(arg);
            const std::size_t i = static_cast<std::size_t>(tt);
            if ((*binding)[i] == nullptr) (*binding)[i] = deduced;
            else if ((*binding)[i] != deduced) {
                *why = "it is '" + (*binding)[i]->describe() + "' in one argument and '" +
                       deduced->describe() + "' in another";
                return false;
            }
        }
        for (std::size_t i = 0; i < pattern->templateArgs().size(); i++) {
            const TemplateArg &p = pattern->templateArgs()[i];
            const TemplateArg &a = arg->templateArgs()[i];
            // **A non-type argument: `V<N>` against `V<3>` gives N=3.** The
            // pattern carries N as a parameter reference; the argument carries a
            // value, and the value is what N is deduced to be.
            if (p.isParam) {
                if (a.isType || a.isParam) {
                    *why = "'" + arg->describe() + "' does not give a value for a "
                           "non-type parameter here";
                    return false;
                }
                const std::size_t j = static_cast<std::size_t>(p.paramIndex);
                if (j < binding->size()) {
                    if ((*binding)[j] != nullptr && values != nullptr &&
                        (*values)[j] != a.value) {
                        *why = "a non-type parameter is deduced two different "
                               "values";
                        return false;
                    }
                    (*binding)[j] = a.type;
                    if (values != nullptr) (*values)[j] = a.value;
                }
                continue;
            }
            if (!p.isType || !a.isType) continue;
            if (p.isTemplate != a.isTemplate || p.isPack != a.isPack) {
                *why = "'" + arg->describe() + "' gives a " +
                       (a.isPack ? "pack" : a.isTemplate ? "template" : "type") +
                       " where the pattern has a " + (p.isPack ? "pack" : p.isTemplate ? "template" : "type");
                return false;
            }
            // `C<int>` for a `template <class...> class C` holds its arguments as one pack, as `Tup<int>` does.
            if (p.isPack) {
                // **`List<Ns...>` against `List<1, 2, 3>`**: the pack takes every member, [temp.deduct.type]/9.
                if (p.expandsParam >= 0) {
                    if (packs == nullptr || static_cast<std::size_t>(p.expandsParam) >= packs->size()) {
                        *why = "a parameter pack cannot be deduced here";
                        return false;
                    }
                    PackMembers &out = (*packs)[static_cast<std::size_t>(p.expandsParam)];
                    if (p.packIsValue != a.packIsValue) {
                        *why = "'" + arg->describe() + "' gives " + (a.packIsValue ? "values" : "types") +
                               " where the pattern's pack takes " + (p.packIsValue ? "values" : "types");
                        return false;
                    }
                    PackMembers got(a.pack);
                    got.values = a.packValues;
                    const bool bound = binding != nullptr && (*binding)[static_cast<std::size_t>(p.expandsParam)] != nullptr;
                    if (bound && (static_cast<const std::vector<const Type *> &>(out) != got ||
                                  out.values != got.values)) {
                        *why = "the parameter pack is deduced two different lists";
                        return false;
                    }
                    out = got;
                    (*binding)[static_cast<std::size_t>(p.expandsParam)] = p.pack[0];
                    continue;
                }
                if (p.pack.size() != a.pack.size()) {
                    *why = "'" + arg->describe() + "' has a different number of arguments";
                    return false;
                }
                if (p.packIsValue) {
                    if (!a.packIsValue) {
                        *why = "'" + arg->describe() + "' gives types where the pattern has values";
                        return false;
                    }
                    for (std::size_t k = 0; k < p.pack.size(); k++) {
                        // `List<M>` in the pattern: M is deduced the member's value, as `V<N>` deduces N.
                        if (p.pack[k]->kind() == Kind::TemplateParam) {
                            const std::size_t j = static_cast<std::size_t>(p.pack[k]->length());
                            if (j >= binding->size()) continue;
                            if ((*binding)[j] != nullptr && values != nullptr && (*values)[j] != a.packValues[k]) {
                                *why = "a non-type parameter is deduced two different values";
                                return false;
                            }
                            (*binding)[j] = a.pack[k];
                            if (values != nullptr) (*values)[j] = a.packValues[k];
                        } else if (p.packValues[k] != a.packValues[k]) {
                            *why = "'" + arg->describe() + "' does not give the pattern's values";
                            return false;
                        }
                    }
                    continue;
                }
                for (std::size_t k = 0; k < p.pack.size(); k++)
                    if (!deduceOne(p.pack[k], a.pack[k], binding, values, why, packs, true)) return false;
                continue;
            }
            if (!deduceOne(p.type, a.type, binding, values, why, packs, true)) return false;
        }
        return true;
    }

    // **What a pointer or an array holds is matched as it is**, qualifiers part of T unless the pattern names them
    // (1.27, [temp.deduct.call]/4): `T *` given `const int *` gives `const int`, `const T *` given `int *` `int`,
    // and `T (&)[N]` given `const char[4]` `const char`.
    if (pattern->isPointer() && arg->isPointer()) {
        const Type *pp = pattern->pointee(), *ap = arg->pointee();
        if (pp->unqualified() != pp) { pp = pp->unqualified(); ap = ap->unqualified(); }
        if (pp->kind() == Kind::TemplateParam || pp->kind() == Kind::Deduced)
            return deduceOne(pp, ap, binding, values, why, packs, true);
        // A function pointee is matched as it is too - decayed again it would be a pointer, and
        // `R (*)(A)` below would never see the function.
        return deduceOne(pp, ap, binding, values, why, packs, nested || pp->isFunction());
    }
    if (pattern->isArray() && arg->isArray()) {
        // **`T (&)[N]` against an `int[3]` gives N=3**, [temp.deduct.type]/8's `type[i]`; the binding
        // marks N deduced and the value is what is read. Every level here: an element does not decay,
        // and recursing would decay `int[4]` in `T (&)[M][N]` to an `int *`.
        while (pattern->isArray() && arg->isArray()) {
            const int j = pattern->boundParam();
            if (j >= 0 && static_cast<std::size_t>(j) < binding->size()) {
                if (arg->length() < 0) {
                    *why = "'" + arg->describe() + "' has no length to give a "
                           "non-type parameter";
                    return false;
                }
                if ((*binding)[j] != nullptr && values != nullptr &&
                    (*values)[j] != arg->length()) {
                    *why = "a non-type parameter is deduced two different values";
                    return false;
                }
                (*binding)[j] = p_.types_.intType();
                if (values != nullptr) (*values)[j] = arg->length();
            }
            pattern = pattern->pointee();
            arg = arg->pointee();
        }
        if (pattern->isArray() || arg->isArray()) return true;
        if (pattern->unqualified() != pattern) { pattern = pattern->unqualified(); arg = arg->unqualified(); }
        if (pattern->kind() == Kind::TemplateParam || pattern->kind() == Kind::Deduced)
            return deduceOne(pattern, arg, binding, values, why, packs, true);
        return deduceOne(pattern, arg, binding, values, why, packs);
    }
    // **`R (*)(A)` against a function pointer** - [temp.deduct.type]/8's `T(*)()` and `T(T)`: the
    // return type and each parameter, matched as they are (1.27, 2026-10-21, review of 1.25, item 3:
    // `callIt(dbl, 21)` for `R callIt(R (*f)(A), A a)` bound nothing and R "appears in no parameter").
    if (pattern->isFunction() && arg->isFunction())
        return matchFunctionParams(pattern, arg, binding, values, why, packs, true);
    // `T S::*` against `int S::*`: the member's type, and the class when it is
    // a parameter too.
    if (pattern->isMemberPointer() && arg->isMemberPointer())
        return deduceOne(pattern->pointee(), arg->pointee(), binding, values, why, packs) &&
               deduceOne(pattern->enclosing(), arg->enclosing(), binding, values, why, packs);

    // Nothing to deduce here. A parameter written out in full does not have to match
    // exactly - an ordinary conversion may still get the argument there - so this is
    // not where a mismatch is reported; overload resolution ranks it after.
    return true;
}

// **[temp.deduct.call]/4.3: a parameter `V<K>`, `V<K> &` or `V<K> *` deduces from a base**
// of the argument's class when the class itself is no `V` - `q * r` for `Q<4> : V<4>` gives
// K = 4. Only at the parameter's top, and only where exactly one base deduces.
bool Templates::deduceFromArgument(const Type *param, const Type *arg,
                                std::vector<const Type *> *binding,
                                std::vector<long long> *values, std::string *why, Packs *packs) {
    // A function's name arrives as its address; `R (&)(A)` deduces from the function itself.
    if (param->isReference() && param->referent()->isFunction() && arg != nullptr && arg->isPointer() &&
        arg->pointee()->isFunction())
        arg = arg->pointee();
    const std::vector<const Type *> before = *binding;
    const std::vector<long long> beforeValues = values ? *values : std::vector<long long>();
    const Packs beforePacks = packs ? *packs : Packs();
    if (deduceOne(param, arg, binding, values, why, packs)) return true;
    if (packs) *packs = beforePacks;
    const bool viaPointer = param->isPointer() && arg != nullptr && arg->isPointer();
    const Type *p = viaPointer ? param->pointee() : param->isReference() ? param->referent() : param;
    const Type *a = viaPointer ? arg->pointee() : arg != nullptr && arg->isReference() ? arg->referent() : arg;
    if (p == nullptr || a == nullptr) return false;
    p = p->unqualified();
    if (!p->isSpecialization() || !a->unqualified()->isStructOrUnion()) return false;
    std::vector<const Type *> bases;
    basesNamed(a, p->templateName(), &bases);
    int found = 0;
    std::vector<const Type *> got;
    std::vector<long long> gotValues;
    Packs gotPacks;
    for (const Type *b : bases) {
        std::vector<const Type *> tryBinding = before;
        std::vector<long long> tryValues = beforeValues;
        Packs tryPacks = beforePacks;
        std::string ignored;
        const Type *as = viaPointer ? p_.types_.pointerTo(b) : b;
        if (!deduceOne(p, viaPointer ? b : as, &tryBinding, values ? &tryValues : nullptr, &ignored,
                       packs ? &tryPacks : nullptr))
            continue;
        if (++found == 1) { got = tryBinding; gotValues = tryValues; gotPacks = tryPacks; }
    }
    if (found != 1) return false;
    *binding = got;
    if (values) *values = gotValues;
    if (packs) *packs = gotPacks;
    return true;
}

// The whole call. Answers false with a reason rather than failing, because a
// name may be both a template and an ordinary function: deduction not
// working is then not an error, it is one fewer candidate.
bool Templates::deduceTemplateArguments(const TemplateDecl &decl,
                                     const std::vector<const Type *> &argTypes,
                                     std::vector<const Type *> *binding,
                                     std::vector<long long> *values,
                                     Packs *packs,
                                     std::string *why, std::size_t explicitCount) {
    // [temp.arg.explicit]/3: the first explicitCount are written, not deduced - read into the pattern as the
    // types and values they are, so an argument meets them by conversion ([temp.arg.explicit]/6).
    const std::vector<const Type *> written(binding->begin(), binding->begin() + static_cast<std::ptrdiff_t>(explicitCount));
    const std::vector<long long> writtenValues(values->begin(), values->begin() + static_cast<std::ptrdiff_t>(explicitCount));
    packs->assign(decl.params.size(), std::vector<const Type *>());
    values->assign(decl.params.size(), 0);

    std::vector<const Type *> pattern(decl.params.size());
    std::vector<long long> none(decl.params.size(), 0);
    for (std::size_t i = 0; i < decl.params.size(); i++)
        pattern[i] = i < explicitCount ? written[i] : p_.types_.templateParam(static_cast<int>(i));
    for (std::size_t i = 0; i < explicitCount; i++) none[i] = (*values)[i] = writtenValues[i];
    std::string ignored;
    const Type *fn = p_.readTemplateDeclaration(decl, pattern, none, &ignored);

    // **A trailing function parameter pack takes every argument the written parameters leave.** It is
    // `Ts... rest`, the pattern's last parameter an expansion - a pack named only inside a parameter's
    // type, `List<Ns...>`, deduces through it - and may be none, so this is `<` and not `!=` on the count.
    const bool hasPack = !decl.params.empty() && decl.params.back().isPack &&
                         !fn->params().empty() && fn->params().back()->kind() == Kind::PackExpansion;
    const std::size_t fixed = hasPack ? fn->params().size() - 1
                                      : fn->params().size();
    // **A parameter with a default needs no argument.** readTemplateDeclaration above has just read
    // the pattern's parameter list, so pendingDefaults_ says which of them have one - and they are
    // a suffix, [dcl.fct.default]/4.
    std::size_t least = fixed;
    for (std::size_t i = 0; i < p_.pendingDefaults_.size() && i < fixed; i++)
        if (p_.pendingDefaults_[i] != 0) { least = i; break; }
    if (hasPack ? argTypes.size() < fixed
                : (argTypes.size() < least || argTypes.size() > fixed)) {
        *why = "it takes " +
               std::string(hasPack || least < fixed ? "at least " : "") +
               std::to_string(hasPack ? fixed : least) +
               " argument(s) and this call gives " +
               std::to_string(argTypes.size());
        return false;
    }
    // Only the arguments there are can be deduced from; the rest are the
    // defaults, filled in by applyDefaults once a candidate is chosen.
    const std::size_t deduceFrom = argTypes.size() < fixed ? argTypes.size()
                                                           : fixed;

    binding->assign(decl.params.size(), nullptr);
    for (std::size_t i = 0; i < explicitCount; i++) (*binding)[i] = written[i];
    for (std::size_t i = 0; i < deduceFrom; i++)
        if (!deduceFromArgument(fn->params()[i], argTypes[i], binding, values, why, packs)) {
            *why = "'" + decl.params[i < decl.params.size() ? i : 0].name +
                   "' cannot be worked out from this call: " + *why;
            return false;
        }
    if (hasPack) {
        std::vector<const Type *> members;
        // Each member deduced as one parameter of the expansion's shape would be: `A &&...` forwards.
        const Type *shape = fn->params().back()->kind() == Kind::PackExpansion ? fn->params().back()->pointee() : nullptr;
        for (std::size_t i = fixed; i < argTypes.size(); i++) {
            const Type *a = argTypes[i];
            if (shape != nullptr && forwardingReference(shape) && a->isReference()) members.push_back(a);
            else if (shape != nullptr && shape->isReference())
                members.push_back(shape->referent()->unqualified() != shape->referent()
                                      ? (a->isReference() ? a->referent() : a)->unqualified()
                                      : (a->isReference() ? a->referent() : a));
            else members.push_back(p_.decayedType(a->isReference() ? a->referent() : a));
        }
        (*packs)[decl.params.size() - 1] = members;
    }
    for (std::size_t i = 0; i < binding->size(); i++) {
        // A pack deduced from an expansion was marked in `binding` by its own parameter; the function
        // parameter pack binds through `packs` alone. Neither is a type to leave in the binding.
        if (decl.params[i].isPack) { (*binding)[i] = nullptr; continue; }
        if ((*binding)[i] != nullptr) continue;
        // [temp.deduct]/7: a default that does not substitute makes the deduction fail, and no more.
        bool took = false;
        try {
            Parser::Trial trial(&p_);
            took = p_.defaultTemplateArgument(decl, i, binding, values, true);
        } catch (const SubstitutionFailure &f) {
            const bool made = !defaultFailure_.empty() && f.why == defaultFailure_;     // 4c: the kernel's failure, held under the check
            if (!made && !defaultFailure_.empty()) defaultReport_["replayed: a type: differ: made a failure, replayed " + f.why]++;
            if (made) defaultReport_["made: a failed substitution, deduced"]++;
            else countDefault(decl.params[i], true);
            defaultFailure_.clear();
            if (f.unsupported) p_.src_.fail(f.pos, f.why);
            *why = "the default argument of '" + decl.params[i].name + "' does not substitute: " + f.why;
            return false;
        }
        if (!defaultFailure_.empty()) defaultReport_["replayed: a type: differ: made a failure, the replay took it"]++;
        defaultFailure_.clear();
        if (took) countDefault(decl.params[i], true);
        if (!took) {
            *why = "'" + decl.params[i].name + "' appears in no parameter, so "
                   "there is nothing in the call to work it out from - write "
                   "the arguments out";
            return false;
        }
    }
    return true;
}

// [temp.arg.nontype]/1: a converted constant expression, which may not narrow. An 8-byte type is
// left alone: the value's own signedness is not kept here.
void Templates::checkNonTypeArgument(const Type *pt, long long v, std::size_t argPos) const {
    if (!(pt->isInteger() && pt->tag().empty() && pt->size(p_.target_) < 8)) return;
    const int bits = pt->kind() == Kind::Bool ? 1 : 8 * pt->size(p_.target_);
    const bool sgn = pt->kind() != Kind::Bool && pt->isSigned(p_.target_);
    const long long lo = sgn ? -(1LL << (bits - 1)) : 0;
    const long long hi = sgn ? (1LL << (bits - 1)) - 1 : (1LL << bits) - 1;
    if (v < lo || v > hi)
        p_.src_.fail(argPos, "the template argument is " + std::to_string(v) +
                          ", which cannot be narrowed to '" + pt->describe() + "'");
}

// Whether a type holds a pattern's `R...` anywhere in a template-id's arguments.
bool Templates::mentionsPackExpansion(const Type *t) {
    if (t == nullptr) return false;
    if (t->unqualified() != t) return mentionsPackExpansion(t->unqualified());
    if (t->isPointer() || t->isArray()) return mentionsPackExpansion(t->pointee());
    if (t->isReference()) return mentionsPackExpansion(t->referent());
    if (!t->isSpecialization()) return false;
    for (std::size_t k = 0; k < t->templateArgs().size(); k++) {
        const TemplateArg &a = t->templateArgs()[k];
        if (a.expandsParam >= 0) return true;
        if (a.isPack) {
            for (std::size_t m = 0; m < a.pack.size(); m++)
                if (mentionsPackExpansion(a.pack[m])) return true;
        } else if (a.isType && mentionsPackExpansion(a.type)) {
            return true;
        }
    }
    return false;
}

// **[temp.param]/11's second sentence**: a function template's pack may be followed by a
// parameter the call can work out - one a function parameter names - or one with a default.
void Templates::requireDeducibleAfterPack(const TemplateDecl &decl, const Type *fn) {
    const std::size_t from = Parser::afterPack(decl.params);
    if (from == static_cast<std::size_t>(-1)) return;
    for (std::size_t i = from; i < decl.params.size(); i++) {
        if (decl.params[i].defBegin != 0 || decl.params[i].isPack) continue;
        bool named = false;
        if (fn != nullptr && fn->kind() == Kind::Function)
            for (std::size_t k = 0; k < fn->params().size() && !named; k++)
                named = mentionsParam(fn->params()[k], i);
        if (!named)
            p_.src_.fail(decl.params[i].pos, "'" + decl.params[i].name + "' follows the parameter pack '" +
                                          decl.params[from - 1].name + "' and no function parameter "
                                          "names it, so a call could never work it out - a parameter "
                                          "after a pack has to be deducible or defaulted");
    }
}

// **A function type against a function type**, for deduction ([temp.deduct.type]/8's `T(T)`) and for a
// partial specialization alike: the return, then each parameter, a trailing `A...` taking the rest of
// the argument's into its pack - `function<R(Args...)>` is that pattern (M1 L1b). Varargs match varargs.
bool Templates::matchFunctionParams(const Type *pattern, const Type *arg, std::vector<const Type *> *binding,
                                 std::vector<long long> *values, std::string *why, Packs *packs,
                                 bool deduce) const {
    const std::vector<const Type *> &pp = pattern->params(), &ap = arg->params();
    const bool rest = !pp.empty() && pp.back()->kind() == Kind::PackExpansion;
    const std::size_t fixed = rest ? pp.size() - 1 : pp.size();
    if (rest ? ap.size() < fixed : pp.size() != ap.size()) {
        *why = "'" + arg->describe() + "' takes a different number of parameters from '" + pattern->describe() + "'";
        return false;
    }
    if (pattern->isVariadicFn() != arg->isVariadicFn() || pattern->refQualifier() != arg->refQualifier() ||
        pattern->isConstThisFn() != arg->isConstThisFn()) {
        *why = "'" + arg->describe() + "' is not of the form '" + pattern->describe() + "'";
        return false;
    }
    auto one = [&](const Type *p, const Type *a) {
        return deduce ? deduceOne(p, a, binding, values, why, packs, true) : matchPattern(p, a, binding, why, packs);
    };
    if (!one(pattern->returns(), arg->returns())) return false;
    for (std::size_t i = 0; i < fixed; i++)
        if (!one(pp[i], ap[i])) return false;
    if (!rest) return true;
    // The expansion's pattern is the pack itself here; a shaped one, `const A &...`, is not read yet.
    const Type *shape = pp.back()->pointee();
    if (shape == nullptr || shape->kind() != Kind::TemplateParam || packs == nullptr ||
        static_cast<std::size_t>(shape->length()) >= packs->size()) {
        *why = "a parameter pack of that shape in a function type cannot be deduced yet";
        return false;
    }
    const std::size_t at = static_cast<std::size_t>(shape->length());
    PackMembers got(std::vector<const Type *>(ap.begin() + static_cast<std::ptrdiff_t>(fixed), ap.end()));
    if ((*binding)[at] != nullptr && static_cast<const std::vector<const Type *> &>((*packs)[at]) != got) {
        *why = "the parameter pack is deduced two different lists";
        return false;
    }
    (*packs)[at] = got;
    // Deduction marks the pack deduced in the binding, as a template-id's pack does; a partial binds it in packs alone.
    if (deduce) (*binding)[at] = shape;
    return true;
}

// [temp.deduct.type]. A pattern that is a pointer matches a pointer and
// nothing else - there is no conversion here for a mismatch to be forgiven
// by, which is what makes this stricter than deduction from a call.
bool Templates::matchPattern(const Type *pattern, const Type *arg,
                          std::vector<const Type *> *binding,
                          std::string *why, Packs *packs, std::vector<long long> *values) const {
    // **The qualifier is asked about before anything else, and both sides must
    // agree.** `Box<const T>` matches `Box<const int>` and not `Box<int>`; `Box<T>`
    // matches both, binding T to the qualified type where there is one.
    if (pattern->unqualified() != pattern) {
        if (arg->unqualified() == arg) {
            *why = "'" + arg->describe() + "' is not const";
            return false;
        }
        return matchPattern(pattern->unqualified(), arg->unqualified(),
                            binding, why, packs, values);
    }

    if (pattern->kind() == Kind::TemplateParam) {
        const std::size_t i = static_cast<std::size_t>(pattern->length());
        if (i >= binding->size()) binding->resize(i + 1);     // partial ordering's binding is sized by the function's parameters
        if ((*binding)[i] == nullptr) { (*binding)[i] = arg; return true; }
        if ((*binding)[i] != arg) {
            *why = "it is '" + (*binding)[i]->describe() + "' in one place and '" +
                   arg->describe() + "' in another";
            return false;
        }
        return true;
    }

    if (pattern->isPointer())
        return arg->isPointer() &&
               matchPattern(pattern->pointee(), arg->pointee(), binding, why, packs, values);
    // `T &` and `T &&` are two patterns: `remove_reference<T &&>` must not take an `int &`.
    if (pattern->isReference())
        return arg->isReference() && arg->isRValueReference() == pattern->isRValueReference() &&
               matchPattern(pattern->referent(), arg->referent(), binding, why, packs, values);
    if (pattern->isArray()) {
        if (!arg->isArray()) return false;
        // `T[N]`: N is a parameter, and the argument's length is its value ([temp.deduct.type]/8).
        const int j = pattern->boundParam();
        if (j >= 0 && values != nullptr && static_cast<std::size_t>(j) < values->size() && arg->length() >= 0)
            (*values)[j] = arg->length();
        else if (pattern->length() != arg->length()) return false;
        return matchPattern(pattern->pointee(), arg->pointee(), binding, why, packs, values);
    }
    if (pattern->isMemberPointer())
        return arg->isMemberPointer() &&
               matchPattern(pattern->pointee(), arg->pointee(), binding, why, packs, values) &&
               matchPattern(pattern->enclosing(), arg->enclosing(), binding, why, packs, values);
    if (pattern->isFunction())
        return arg->isFunction() && matchFunctionParams(pattern, arg, binding, nullptr, why, packs, false);

    if (pattern->isSpecialization()) {
        // `S<C<int>>` against `S<Box<int>>`: the template itself is what C is bound to.
        int tt;
        const bool viaParam = ttRefName(pattern->templateName(), &tt);
        if (!arg->isSpecialization() ||
            (!viaParam && arg->templateName() != pattern->templateName()) ||
            arg->templateArgs().size() != pattern->templateArgs().size())
            return false;
        if (viaParam) {
            const Type *deduced = templateOf(arg);
            const std::size_t i = static_cast<std::size_t>(tt);
            if ((*binding)[i] == nullptr) (*binding)[i] = deduced;
            else if ((*binding)[i] != deduced) return false;
        }
        for (std::size_t i = 0; i < pattern->templateArgs().size(); i++) {
            const TemplateArg &p = pattern->templateArgs()[i];
            const TemplateArg &a = arg->templateArgs()[i];
            if (p.isType != a.isType || p.isTemplate != a.isTemplate || p.isPack != a.isPack) return false;
            if (p.isPack) {
                if (p.expandsParam >= 0 || p.pack.size() != a.pack.size() || p.packIsValue != a.packIsValue)
                    return false;
                if (p.packIsValue) {
                    for (std::size_t k = 0; k < p.pack.size(); k++)
                        if (p.pack[k]->kind() != Kind::TemplateParam && p.packValues[k] != a.packValues[k])
                            return false;
                    continue;
                }
                for (std::size_t k = 0; k < p.pack.size(); k++)
                    if (!matchPattern(p.pack[k], a.pack[k], binding, why)) return false;
                continue;
            }
            if (!p.isType) {
                // Two expressions are one argument only as one interned node: [temp.over.link]/5.
                if (p.expr != nullptr || a.expr != nullptr) {
                    if (p.expr != a.expr) return false;
                    continue;
                }
                if (p.value != a.value) return false;
                continue;
            }
            if (!matchPattern(p.type, a.type, binding, why)) return false;
        }
        return true;
    }

    if (pattern != arg) {
        *why = "'" + arg->describe() + "' is not '" + pattern->describe() + "'";
        return false;
    }
    return true;
}

// `Box<T *>` - read with this specialization's own parameters bound to
// themselves, so what comes out is a pattern rather than a type.
void Templates::partialArguments(TemplateDecl::Partial *ps,
                              const std::vector<TemplateParam> &primary) {
    const std::size_t count = primary.size();
    // **A variadic primary is not written a fixed number of arguments**: a pack
    // stands for a list, so the closing angle says where the pattern stops and not
    // the parameter count - which gave "more arguments than parameters" before.
    const bool variadic = !primary.empty() && primary.back().isPack;
    p_.expect("<");
    const bool wasInArgs = p_.inTemplateArgs_;
    const bool wasPattern = p_.patternOnly_;
    p_.inTemplateArgs_ = true;
    p_.patternOnly_ = true;

    std::vector<Shadow> undo;
    std::vector<const Type *> binding(ps->params.size());
    std::vector<long long> values(ps->params.size(), 1);
    for (std::size_t i = 0; i < ps->params.size(); i++)
        binding[i] = ps->params[i].type == nullptr || ps->params[i].isPack
                         ? p_.types_.templateParam(static_cast<int>(i))
                         : ps->params[i].type;
    bindTemplateParameters(ps->params, binding, values,
                           Packs(), &undo);
    // A non-type parameter written as an array bound, `is_array<T[N]>`, is the pattern's N (M1).
    std::map<std::string, int> boundWas;
    for (std::size_t i = 0; i < ps->params.size(); i++)
        if (ps->params[i].type != nullptr && !ps->params[i].isPack) {
            auto had = p_.nonTypePatternParams_.find(ps->params[i].name);
            boundWas[ps->params[i].name] = had == p_.nonTypePatternParams_.end() ? -1 : had->second;
            p_.nonTypePatternParams_[ps->params[i].name] = static_cast<int>(i);
        }

    for (std::size_t i = 0; variadic ? !p_.atClosingAngle() : i < count; i++) {
        if (i > 0) p_.expect(",");
        TemplateDecl::Partial::Arg a;

        // `R...` - this specialization's own pack, standing for everything
        // the fixed arguments before it did not take.
        if (p_.peek().kind == TokenKind::Ident && p_.peekAt(1).is("...")) {
            std::size_t k = ps->params.size();
            for (std::size_t j = 0; j < ps->params.size(); j++)
                if (ps->params[j].isPack && ps->params[j].name == p_.peek().text)
                    k = j;
            if (k < ps->params.size()) {
                a.isType = true;
                a.isPackExpansion = true;
                a.param = k;
                p_.at_ += 2;
                ps->args.push_back(a);
                continue;
            }
        }
        // **A non-type argument that is one of our own parameters is the only
        // shape of one that deduces**, so it is recognised by its tokens
        // before it can be folded into the value it was bound to.
        std::size_t which = ps->params.size();
        if (p_.peek().kind == TokenKind::Ident)
            for (std::size_t k = 0; k < ps->params.size(); k++)
                if (ps->params[k].type != nullptr &&
                    ps->params[k].name == p_.peek().text) which = k;
        if (which < ps->params.size() &&
            (p_.peekAt(1).is(",") || p_.peekAt(1).is(">") || p_.peekAt(1).is(">>"))) {
            a.isType = false;
            a.isParam = true;
            a.param = which;
            p_.at_++;
        } else if (p_.atTypeName()) {
            const std::size_t tpos = p_.peek().pos;
            Parser::StorageClass sc;
            Parser::Qualifiers quals;
            const Type *base = p_.specifiers(&sc, &quals);
            Parser::Declared d = p_.declarator(base, true);
            a.isType = true;
            a.type = d.type;
            // `Box<R...>` inside a partial's argument: matchPattern binds types, and a pack is a list.
            if (mentionsPackExpansion(d.type))
                p_.src_.fail(tpos, "a pack expanded inside a nested template-id in a partial specialization's "
                                "arguments is not supported yet - 'R...' as an argument of its own is");
        } else {
            a.isType = false;
            a.value = p_.constantExpression("a template argument");
        }
        ps->args.push_back(a);
    }
    if (!p_.atClosingAngle())
        p_.src_.fail(p_.peek().pos, "this specialization gives more arguments than "
                              "the template has parameters");
    p_.takeClosingAngle();
    // A pack expansion may only be last: everything after it could never be
    // told apart from a member of it. Same rule, and the same reason, as a
    // pack having to be the last *parameter*.
    for (std::size_t i = 0; i + 1 < ps->args.size(); i++)
        if (ps->args[i].isPackExpansion)
            p_.src_.fail(ps->params.empty() ? 0 : ps->params[0].pos,
                      "a pack expansion has to be the last argument of a "
                      "specialization - anything after it could never be told "
                      "apart from one of its members");

    for (const std::pair<const std::string, int> &w : boundWas) {
        if (w.second < 0) p_.nonTypePatternParams_.erase(w.first);
        else p_.nonTypePatternParams_[w.first] = w.second;
    }
    unbindTemplateParameters(undo);
    p_.inTemplateArgs_ = wasInArgs;
    p_.patternOnly_ = wasPattern;
}

// [temp.class.order], asked the standard's own way: A is at least as specialized as
// B when B's pattern matches A's. A's parameters stand as opaque types while that
// happens, which is exactly what Kind::TemplateParam already is.
bool Templates::atLeastAsSpecialized(const TemplateDecl::Partial &a,
                                  const TemplateDecl::Partial &b) const {
    std::vector<const Type *> binding(b.params.size());
    std::string why;
    for (std::size_t i = 0; i < a.args.size() && i < b.args.size(); i++) {
        if (a.args[i].isType != b.args[i].isType) return false;
        if (!a.args[i].isType) {
            if (b.args[i].isParam) continue;      // a parameter takes anything
            if (a.args[i].isParam) return false;
            if (a.args[i].value != b.args[i].value) return false;
            continue;
        }
        if (!matchPattern(b.args[i].type, a.args[i].type, &binding, &why))
            return false;
    }
    return true;
}

bool Templates::moreSpecialized(const TemplateDecl::Partial &a,
                             const TemplateDecl::Partial &b) const {
    return atLeastAsSpecialized(a, b) && !atLeastAsSpecialized(b, a);
}

// Which partial specialization these arguments ask for.
std::size_t Templates::choosePartial(const TemplateDecl &decl,
                                  const std::vector<TemplateArg> &args,
                                  std::vector<const Type *> *binding,
                                  std::vector<long long> *values,
                                  Packs *packs,
                                  std::size_t pos) {
    std::vector<std::size_t> fits;
    Packs bindings;
    std::vector<std::vector<long long> > valueSets;
    std::vector<Packs > packSets;

    // **The arguments arrive as one pack when the primary is variadic.**
    // `L<int, char>` against `template <class... Ts>` is a single TemplateArg
    // holding both, so the list is flattened here and every pattern matched on it.
    std::vector<TemplateArg> flat;
    for (std::size_t i = 0; i < args.size(); i++) {
        if (!args[i].isPack) { flat.push_back(args[i]); continue; }
        for (std::size_t k = 0; k < args[i].pack.size(); k++) {
            TemplateArg one;
            one.isType = !args[i].packIsValue;
            one.type = args[i].pack[k];
            if (args[i].packIsValue) one.value = args[i].packValues[k];
            flat.push_back(one);
        }
    }

    for (std::size_t p = 0; p < decl.partials.size(); p++) {
        const TemplateDecl::Partial &ps = decl.partials[p];

        // A trailing `R...` takes everything the fixed arguments leave, so
        // the arity it demands is a minimum rather than an equality.
        const bool takesRest = !ps.args.empty() &&
                               ps.args.back().isPackExpansion;
        const std::size_t fixed = takesRest ? ps.args.size() - 1
                                            : ps.args.size();
        if (takesRest ? flat.size() < fixed : ps.args.size() != flat.size())
            continue;

        std::vector<const Type *> b(ps.params.size());
        std::vector<long long> v(ps.params.size(), 0);
        Packs pk(ps.params.size());
        std::string why;
        bool ok = true;
        for (std::size_t i = 0; i < fixed && ok; i++) {
            const TemplateDecl::Partial::Arg &a = ps.args[i];
            if (a.isType != flat[i].isType) { ok = false; break; }
            if (!a.isType) {
                if (a.isParam) v[a.param] = flat[i].value;
                else if (a.value != flat[i].value) ok = false;
                continue;
            }
            if (!matchPattern(a.type, flat[i].type, &b, &why, &pk, &v)) ok = false;
        }
        if (ok && takesRest) {
            const TemplateDecl::Partial::Arg &tail = ps.args.back();
            const bool wantsValues = ps.params[tail.param].type != nullptr;
            for (std::size_t i = fixed; i < flat.size() && ok; i++) {
                if (flat[i].isType == wantsValues) { ok = false; break; }
                pk[tail.param].push_back(flat[i].type);
                if (wantsValues) pk[tail.param].values.push_back(flat[i].value);
            }
        }
        // A pack parameter binds through `pk` and never through `b`, so it is
        // not the unbound-parameter fault this is looking for.
        for (std::size_t i = 0; ok && i < ps.params.size(); i++)
            if (ps.params[i].type == nullptr && !ps.params[i].isPack &&
                b[i] == nullptr) ok = false;
        if (!ok) continue;
        fits.push_back(p);
        bindings.push_back(b);
        valueSets.push_back(v);
        packSets.push_back(pk);
    }

    if (fits.empty()) return static_cast<std::size_t>(-1);

    // **One has to beat every other, and "not beaten" is not the same as "beats".**
    // `P<A, int>` and `P<int, B>` given `P<int, int>`: neither matches the other, so
    // the program is ambiguous rather than settled by whichever came first.
    std::size_t best = 0;
    for (std::size_t k = 1; k < fits.size(); k++)
        if (moreSpecialized(decl.partials[fits[k]], decl.partials[fits[best]]))
            best = k;
    for (std::size_t k = 0; k < fits.size(); k++)
        if (k != best &&
            !moreSpecialized(decl.partials[fits[best]], decl.partials[fits[k]]))
            p_.src_.fail(pos, "'" + decl.name + "' has two partial "
                           "specializations that fit these arguments and "
                           "neither is more specialized than the other");

    *binding = bindings[best];
    *values = valueSets[best];
    if (packs != nullptr) *packs = packSets[best];
    return fits[best];
}

// `Box<int, 3>` as a type - rung 5.4: replays `struct Box { ... };` with the arguments bound, told the tag.
// The class's tokens from `start` read under a binding: the class made under `tag`, its member bodies held in `bodies`.
// The key the partial specialization whose body starts there was written with: `class` or not.
static bool partialClassKey(const TemplateDecl &decl, std::size_t bodyAt) {
    for (const TemplateDecl::Partial &ps : decl.partials)
        if (ps.bodyAt == bodyAt) return ps.classKey;
    return false;
}

const Type *Templates::readClassBody(const TemplateDecl &decl, const std::string &tag, bool partial, std::size_t start,
                                     const std::vector<TemplateArg> &args, const std::vector<TemplateParam> &useParams,
                                     const std::vector<const Type *> &useBinding, const std::vector<long long> &useValues,
                                     const Packs &packs, std::vector<Parser::PendingBody> *bodies, std::vector<Shadow> *kept) {
    const std::size_t resume = p_.at_;
    std::vector<Shadow> mine;
    // A read keeps the parameters bound for the member bodies and takes them back itself, refused or not.
    std::vector<Shadow> &undo = kept != nullptr ? *kept : mine;
    // **A chosen partial binds its own pack, not the primary's.** `L<T, R...>` on
    // `L<int, char, long>` leaves R holding {char, long}, which is what the replayed
    // body has to see - the primary's Ts is not in scope at all.
    bindTemplateParameters(useParams, useBinding, useValues, packs, &undo);
    p_.at_ = start;
    reentered("jump: a class body");
    // **A specialization is not a member of whatever class asked for it.**
    std::vector<const Type *> outerClasses;
    outerClasses.swap(p_.classStack_);
    const Type *outerCurrent = p_.currentClass_;
    p_.currentClass_ = nullptr;
    const std::string outerInline = p_.inlineOwner_;
    p_.inlineOwner_.clear();
    // **The `>>` mark is one slot and this parse can spend it.**
    const std::size_t outerAngle = p_.angleSplit_;

    // **The class being read around this one keeps its own**: a member template recorded after
    // `Vec<N>` in Mat's body would otherwise capture Vec's parameters as Mat's.
    const std::vector<TemplateArg> outerArgs = p_.instantiatingArgs_;
    const std::string outerNamespace = p_.instantiatingNamespace_, outerName = p_.instantiatingName_;
    const auto outerParams = p_.instantiatingParams_;
    const auto outerBinding = p_.instantiatingBinding_;
    const auto outerValues = p_.instantiatingValues_;
    p_.classInstantiationTag_ = tag;
    if (partial) p_.classInstantiationOf_ = decl.name;
    p_.instantiatingArgs_ = args;
    p_.instantiatingNamespace_ = decl.ns;
    p_.instantiatingName_ = partial ? std::string() : decl.name;
    p_.instantiatingParams_ = useParams;
    p_.instantiatingBinding_ = useBinding;
    p_.instantiatingValues_ = useValues;
    p_.heldForSpecialization_.clear();
    const bool wasDeferring = p_.deferSpecializationBodies_;
    p_.deferSpecializationBodies_ = true;
    Parser::StorageClass sc;
    Parser::Qualifiers quals;
    // Nor in a class template's: `V<3> N(...)` made V<3> read its own `double s[N]` as the local.
    std::unique_ptr<Parser::LocalsHidden> hidden(new Parser::LocalsHidden(&p_));
    // And its body names things in its own namespace, as a function template's does, wherever it is used from.
    const std::vector<std::string> outerStack = p_.namespaceStack_;
    p_.namespaceStack_ = Parser::namespacePathStack(decl.ns);
    p_.readLayout_ = kept != nullptr;      // a read's class is laid out over its dependent members and bases
    const Type *made = partial
        ? p_.structOrUnionSpecifier(Kind::Struct, partialClassKey(decl, start))
        : p_.specifiers(&sc, &quals);
    p_.readLayout_ = false, lastReadEnd_ = p_.at_ - 1;     // the class's `}`
    p_.namespaceStack_ = outerStack;
    p_.angleSplit_ = outerAngle;
    p_.classInstantiationTag_.clear();
    p_.classInstantiationOf_.clear();
    p_.instantiatingArgs_ = outerArgs;
    p_.instantiatingNamespace_ = outerNamespace;
    p_.instantiatingName_ = outerName;
    p_.instantiatingParams_ = outerParams;
    p_.instantiatingBinding_ = outerBinding;
    p_.instantiatingValues_ = outerValues;
    hidden.reset();
    p_.classStack_.swap(outerClasses);
    p_.currentClass_ = outerCurrent;
    p_.inlineOwner_ = outerInline;
    p_.deferSpecializationBodies_ = wasDeferring;
    bodies->swap(p_.heldForSpecialization_);

    if (kept == nullptr) unbindTemplateParameters(undo);
    p_.at_ = resume;
    return made;
}

// [class.local]: each local class the read body declares a variable of, made for the instance `which` as the replay names it.
std::string Templates::localClassesMade(syntax::NodeId body, std::size_t which, const std::vector<FrameEvent> &steps, Substituted *s,
                                        std::vector<PendingBody> *closures) {
    std::vector<const Type *> found;
    std::vector<const Type *> dig;
    for (const FrameEvent &e : steps)
        if (e.kind == 'd') dig.push_back(e.type);
    for (std::vector<syntax::NodeId> work(1, body); !work.empty(); ) {
        const syntax::NodeId id = work.back();
        work.pop_back();
        const bool lambda = p_.syntaxTree_.node(id).kind == syntax::Kind::Lambda;     // its call operator is a body of its own
        if (lambda && p_.lambdaFacts_.count(id.v) == 0) return "a lambda whose captures the read did not record whole";
        for (std::uint32_t c = 0; !lambda && c < p_.syntaxTree_.node(id).count; c++) work.push_back(p_.syntaxTree_.child(id, c));
        if (p_.syntaxTree_.node(id).kind != syntax::Kind::Var) continue;
        const std::unordered_map<std::uint32_t, const Type *>::const_iterator d = p_.declaredTypes_.find(id.v);
        if (d != p_.declaredTypes_.end()) dig.push_back(d->second);
    }
    while (!dig.empty()) {
        const Type *u = dig.back();
        dig.pop_back();
        if (u == nullptr) continue;
        if (u->unqualified() != u) { dig.push_back(u->unqualified()); continue; }
        if (u->isPointer() || u->isArray()) { dig.push_back(u->pointee()); continue; }
        if (u->isReference()) { dig.push_back(u->referent()); continue; }
        if (!u->isStructOrUnion()) continue;
        if (Parser::underRead(u->tag())) {
            if (std::find(found.begin(), found.end(), u) == found.end()) found.push_back(u);
            continue;
        }
        for (const TemplateArg &a : u->templateArgs())
            if (a.isType) dig.push_back(a.type);
    }
    std::sort(found.begin(), found.end(), [&](const Type *a, const Type *b) { return p_.localClassAt_[a->tag()] < p_.localClassAt_[b->tag()]; });
    const std::string &owner = p_.lookup_.functions_[which].symbol;
    // A made closure's call operator still to make: one the replay or an earlier asking defined is owed nothing.
    const auto owed = [&](const Type *read, const Type *made) {
        const std::map<std::string, Parser::ClosureRead>::const_iterator lam = p_.closureRead_.find(read->tag());
        const std::vector<std::size_t> *call = p_.lookup_.overloadsOf(made->tag() + "::operator()");
        if (lam == p_.closureRead_.end() || call == nullptr || p_.lookup_.functions_[(*call)[0]].defined) return;
        closures->push_back(PendingBody{ made->tag(), lam->second.start, made->localName(), made->tag() + "::operator()", (*call)[0] });
    };
    for (const Type *r : found) {
        if (readLocalMade(*s, r)) continue;     // a closure's own, in its call operator: made with the body around it
        const std::map<std::string, Parser::ClosureRead>::const_iterator lam = p_.closureRead_.find(r->tag());
        const bool closure = lam != p_.closureRead_.end();
        if (!r->isComplete() || r->polymorphic() || !r->bases().empty() || !r->staticMembers().empty() || r->enclosing() != nullptr)
            return "a local class incomplete, polymorphic, or with a base, a static member or an enclosing class";
        for (const Member &m : r->members()) {
            const Type *t = m.type;
            while (t->unqualified() != t || t->isPointer() || t->isArray() || t->isReference())
                t = t->unqualified() != t ? t->unqualified() : t->isReference() ? t->referent() : t->pointee();
            // A closure's capture over the parameters is laid under the binding: `this`, or a reference.
            const bool over = closure && (m.type->isPointer() || m.type->isReference()) ? p_.dependentType(substitute(*s, m.type).type) : p_.dependentType(m.type);
            if (over || (t->isStructOrUnion() && Parser::underRead(t->tag())) || p_.memberInit_.count(r->tag() + "::" + m.name) != 0)
                return "a local class whose member is over the parameters, a local class, or has an initialiser";
        }
        const Type *const call = closure ? substitute(*s, lam->second.call).type : nullptr;
        if (closure && p_.dependentType(call)) return "a lambda whose call operator's type the binding does not carry";
        if (closure && (r->nonTrivialCopy() || r->hasDestructor())) return "a lambda whose closure has a copy constructor or a destructor of its own";
        if (!closure && r->localName().compare(0, 2, "$_") == 0) return "a lambda with no capture, or one whose call operator the read did not keep";
        if (!closure && p_.plainLocals_.count(r->tag()) == 0) return "a local class with a member function, a nested type or a braced member of its own";
        const std::map<std::string, const Type *>::const_iterator had = localsMade_.find(owner + " " + r->tag());
        if (had != localsMade_.end()) {
            s->needed.push_back(std::make_pair(r, had->second));
            owed(r, had->second);
            continue;
        }
        const std::string local = r->localName();
        std::string base = r->tag().substr(6, r->tag().size() - 6 - local.size() - 2);
        while (!base.empty() && std::isdigit(static_cast<unsigned char>(base.back()))) base.pop_back();
        if (!base.empty() && base.back() == '$') base.pop_back();
        const std::size_t firstAt = p_.localClassAt_[r->tag()];
        const Type *replayed = nullptr;     // the replay's own, where it stood first
        for (const std::pair<const std::string, std::string> &o : p_.localClassOwner_)
            if (o.second == owner && p_.localClassAt_[o.first] == firstAt && !Parser::underRead(o.first)) {
                const Type *t = p_.lookup_.findTypedef(closure ? o.first : p_.tagKey(r->kind() == Kind::Union ? "union" : "struct", o.first));
                if (t != nullptr && t->isStructOrUnion() && t->localName() == local && t->isComplete()) replayed = t;
            }
        if (replayed != nullptr) {
            localsMade_[owner + " " + r->tag()] = replayed;
            s->needed.push_back(std::make_pair(r, replayed));
            continue;
        }
        std::string qualified = base + "::" + local;
        for (int n = 2; p_.localClassOwner_.count(qualified) != 0; n++) qualified = base + "$" + std::to_string(n) + "::" + local;
        Type *type = p_.types_.structType(r->kind(), qualified);
        if (type->isComplete()) return "a local class whose instance name is taken";
        type->setLocalName(local);
        type->setDeclaredClass(r->declaredClass());
        type->setBeingDefined();
        type->setLocalOwner(owner);
        std::vector<std::size_t> &named = p_.localClassesNamed_[owner + "::" + local];
        std::size_t index = 0;
        while (!closure && index < named.size() && named[index] != firstAt) index++;
        if (!closure && index == named.size()) named.push_back(firstAt);
        type->setLocalIndex(static_cast<int>(index));
        p_.localClassOwner_[qualified] = owner;
        p_.localClassAt_[qualified] = firstAt;
        const std::map<std::string, const Type *>::const_iterator outer = p_.localClassOuter_.find(r->tag());
        if (outer != p_.localClassOuter_.end()) p_.localClassOuter_[qualified] = outer->second;
        p_.lookup_.declareTypeName(closure ? qualified : p_.tagKey(r->kind() == Kind::Union ? "union" : "struct", qualified), type);
        ClassLaidOut laid;
        laidFromRead(r, *s, &laid);
        const Type *made = p_.completeClass(type, qualified, false, laid, p_.at_);
        localsMade_[owner + " " + r->tag()] = made;
        s->needed.push_back(std::make_pair(r, made));
        if (!closure) { p_.premadeLocals_[owner + " " + std::to_string(firstAt)] = type; continue; }
        closureDeclared(r, type, lam->second.at, lam->second.pos, lam->second.constThis, call, *s);
        owed(r, made);
    }
    return std::string();
}

// A made closure given what lambdaExpression gives its replay's: the class it was written in, its function's constants,
// and its call operator, declared under the binding.
void Templates::closureDeclared(const Type *read, Type *made, std::size_t at, std::size_t pos, bool constThis, const Type *call, const Substituted &s) {
    const std::string &tag = made->tag();
    const std::map<std::string, const Type *>::const_iterator outer = p_.closureOuter_.find(read->tag()), scope = p_.closureScope_.find(read->tag());
    if (outer != p_.closureOuter_.end()) p_.closureOuter_[tag] = substitute(s, outer->second).type;
    if (scope != p_.closureScope_.end()) p_.closureScope_[tag] = substitute(s, scope->second).type;
    p_.closureConstants_[tag] = p_.closureConstants_[read->tag()];
    if (p_.classes_.copyConstructorOf(made) != nullptr || p_.classes_.moveConstructorOf(made) != nullptr) made->setNonTrivialCopy(true);
    if (p_.destructorOf(made) != nullptr) made->setHasDestructor(true);
    Parser::Declared d;
    d.name = "operator()";
    d.type = call;
    d.pos = pos;
    p_.declareMember(tag, d, constThis, RefQual::None, Access::Public, false, false);
    p_.premadeClosures_[made->localOwner() + " " + std::to_string(at)] = made;
}

// A type naming, through cv, pointers, references and arrays, a read's local class `s` has made for its instance.
bool Templates::readLocalMade(const Substituted &s, const Type *t) const {
    while (t->unqualified() != t || t->isPointer() || t->isReference() || t->isArray())
        t = t->unqualified() != t ? t->unqualified() : t->isReference() ? t->referent() : t->pointee();
    for (const std::pair<const Type *, const Type *> &n : s.needed)
        if (n.first == t && Parser::underRead(t->tag())) return true;
    return false;
}

// An argument naming the read's own local class or closure, through pointers, references and other ids.
bool Templates::overReadLocal(const std::vector<TemplateArg> &args) const {
    for (const TemplateArg &arg : args) {
        const Type *u = arg.isType ? arg.type : nullptr;
        while (u != nullptr && (u->isPointer() || u->isReference() || u->unqualified() != u))
            u = u->unqualified() != u ? u->unqualified() : u->isPointer() ? u->pointee() : u->referent();
        if (u != nullptr && (Parser::underRead(u->tag()) || (u->isStructOrUnion() && overReadLocal(u->templateArgs())))) return true;
    }
    return false;
}

const Type *Templates::instantiateClass(const TemplateDecl &decl, std::size_t pos) {
    // Before the arguments are read: `A<A<A<...>>>` instantiates from the inside out, through here.
    const Parser::Nesting deep(&p_, pos, "template instantiation");
    std::vector<const Type *> binding;
    std::vector<long long> values;
    std::vector<TemplateArg> args;
    Packs packs;
    p_.templateArguments(decl, &binding, &values, &args, &packs);

    // [temp.alias]/2: an alias template's id is its type-id with the arguments substituted.
    if (decl.isAlias) {
        const std::size_t resume = p_.at_;
        std::vector<Shadow> undo;
        struct Unbind {
            Parser *p; std::vector<Shadow> *u;
            ~Unbind() { p->tmpl_.unbindTemplateParameters(*u); }
        } unbind{ &p_, &undo };
        const DoorAt alias(this, "alias");
        bindTemplateParameters(decl.params, binding, values, packs, &undo);
        count(AliasId);
        p_.at_ = decl.aliasAt;
        reentered("jump: an alias's type-id");
        Parser::StorageClass sc;
        Parser::Qualifiers quals;
        const Type *base = p_.specifiers(&sc, &quals);
        const Type *t = p_.declarator(base, true).type;
        p_.at_ = resume;
        return t;
    }
    const std::string tag = specializationKey(decl.name, args);
    if (p_.patternOnly_ && readPattern_.count(tag) != 0) return readPattern_[tag];     // a class door's read: the class itself
    if (p_.patternOnly_ && !readingTag_.empty() && tag == readingTag_)                // ... and while its body is read
        if (const Type *own = p_.lookup_.findTypedef(readingRead_)) return own;

    // **A pattern's `C<T>`**, the stand-in applied: a shape deduction matches and Itanium spells `T_I...E`.
    if (decl.ttParam >= 0) {
        Type *shallow = p_.types_.structType(Kind::Struct, tag);
        if (!shallow->isSpecialization()) {
            shallow->setSpecialization(decl.name, args);
            if (classDoor_) readShallow_.push_back(shallow);
        }
        p_.lookup_.declareTypeName(tag, shallow);
        return shallow;
    }

    // A pattern's id over a parameter is shallow; one naming none is a real class (`enable_if<2 + 2 == 4, int>`).
    if (p_.patternOnly_ && p_.dependentArgs(args)) return shallowId(decl, tag, args);

    if (const Type *had = p_.lookup_.findTypedef(tag)) {
        asked(tag, pos);
        return had;
    }
    if (p_.patternUses_) return heldForRead(decl, tag, binding, values, args, packs, pos);
    return makeClass(decl, tag, binding, values, args, packs, pos);
}

// A class cannot be unmade when the read's layer goes: one the program has not asked for is held incomplete under its tag;
// what needs its members refuses there by name, and the read is made again with the class made below it (makeWanted).
const Type *Templates::heldForRead(const TemplateDecl &decl, const std::string &tag, const std::vector<const Type *> &binding,
                                   const std::vector<long long> &values, const std::vector<TemplateArg> &args, const Packs &packs,
                                   std::size_t pos) {
    Type *named = p_.types_.structType(Kind::Struct, tag);
    if (!named->isSpecialization()) {
        named->setSpecialization(decl.name, args);
        named->setTemplateNamespace(decl.ns);
        named->noteClassKey(decl.classKey);
    }
    if (!named->isComplete()) {
        p_.readHeld_.insert(named);
        if (held_.count(named) == 0) held_[named] = Held{ decl, binding, values, args, packs, pos };
    }
    return named;
}

// The class `tag` made for good: its partial chosen, its body read under the arguments, its member bodies owed.
const Type *Templates::makeClass(const TemplateDecl &decl, const std::string &tag, const std::vector<const Type *> &binding, const std::vector<long long> &values,
                                 const std::vector<TemplateArg> &args, const Packs &packs, std::size_t pos) {
    const std::size_t logFrom = seatLog_.size(), fnFrom = p_.lookup_.functions_.size();
    const Parser::ReplayUses replayed(&p_);
    const DoorAt classDoor(this, "class");

    // **A partial specialization is chosen before anything is replayed**, and what
    // it changes is which tokens get replayed and with which parameters bound. The
    // tag does not change, which keeps the mangling and every lookup the same.
    std::vector<const Type *> useBinding = binding;
    std::vector<long long> useValues = values;
    std::vector<TemplateParam> useParams = decl.params;
    Packs usePacks;
    const std::size_t which = choosePartial(decl, args, &useBinding, &useValues,
                                            &usePacks, pos);
    const bool partial = which != static_cast<std::size_t>(-1);
    if (partial) useParams = decl.partials[which].params;

    // **Asked after the partial is chosen, not before.**
    if (!partial && !decl.defined) {
        Type *shallow = p_.types_.structType(Kind::Struct, tag);
        if (!shallow->isSpecialization()) {
            shallow->setSpecialization(decl.name, args);
            shallow->setTemplateNamespace(decl.ns);
            shallow->noteClassKey(decl.classKey);
        }
        return shallow;
    }

    const std::size_t start = partial ? decl.partials[which].bodyAt : decl.afterParams;
    count(ClassBody);
    // A base named through a parameter, counted: a `:` in the head and a parameter's name before the `{`.
    bool colon = false, dependent = false;
    for (std::size_t t = start; t < p_.tokens_.size() && !p_.tokens_[t].is("{") && !p_.tokens_[t].is(";"); t++) {
        colon = colon || p_.tokens_[t].is(":");
        for (std::size_t q = 0; colon && q < useParams.size(); q++) dependent = dependent || p_.tokens_[t].text == useParams[q].name;
    }
    if (dependent) count(DependentBase);
    std::vector<Parser::PendingBody> bodies;
    Substituted early;
    early.values = useValues, early.packs = partial ? usePacks : packs;
    // A body whose read was refused (`sizeof(T) > 4 || INT_MAX + 1 > 0` read as no constant) has no read class: the replay's alone.
    const bool readless = substitute_ && !p_.patternUses_ && readClass_.count(start) == 0;
    // An id naming the class itself (`__deque_iterator<T, T &, T *, deque>`): its tag declared first, as the replay declares it.
    Type *ahead = substitute_ && !p_.patternUses_ && !readless && !partial && namesItself(start) ? p_.types_.structType(readClass_.at(start)->kind(), tag) : nullptr;
    if (ahead != nullptr && !ahead->isSpecialization()) {     // spelled as the replay's head spells it, for the ids' names
        ahead->setSpecialization(decl.name, args);
        ahead->setTemplateNamespace(decl.ns);
        ahead->noteClassKey(decl.classKey);
    }
    if (ahead != nullptr) readStands(start, ahead, &early);
    // The ids classShape wants made before the class, in the body's order, each at Made (the kernel's id step); else what stopped it.
    std::string met;
    if (substitute_ && !p_.patternUses_ && !readless) {
        Substituted s;
        s.values = useValues, s.packs = early.packs;
        if (ahead != nullptr) readStands(start, ahead, &s);     // the class itself, as an id's argument, the tag declared ahead
        std::vector<const Type *> wanted;
        const std::string first = classBefore(start, useParams, useBinding, &s, &wanted);
        met = first.compare(0, 18, "made from the read") != 0 ? first : fromReadWhyNot(start);
        for (std::size_t k = 0; met.empty() && k < wanted.size(); k++) {
            const Substitution m = substitute(s, wanted[k], At{pos});
            if (m.carried()) s.from.push_back(wanted[k]), s.to.push_back(m.type);     // an id's argument, as the next one reads it
        }
    }
    const std::string before = readless ? std::string("replayed: a body whose read was refused")
                             : substitute_ && !p_.patternUses_ ? classBefore(start, useParams, useBinding, &early) : std::string();
    const std::size_t typedefsFrom = p_.lookup_.typedefs_.size();
    // Step (1): a class the door takes made from the read, its written members and held bodies too; the replay beside under the check.
    std::string fromRead = before.compare(0, 18, "made from the read") == 0 ? fromReadWhyNot(start) : "-";
    if (fromRead.empty() && checkBodies_) fromRead = "beside: the replay the program's, under -check=templates";
    Substituted bound;
    bound.values = useValues, bound.packs = early.packs;
    if (ahead != nullptr) readStands(start, ahead, &bound);
    if (fromRead.empty()) classShape(start, useParams, useBinding, &bound);
    const Type *made = fromRead.empty() ? classFromRead(decl, tag, partial, start, args, bound, pos, &bodies, useParams, useBinding, useValues)
                     : readClassBody(decl, tag, partial, start, args, useParams, useBinding, useValues, partial ? usePacks : packs, &bodies, nullptr);
    if (fromRead != "-") replayCensus_["class: " + (fromRead.empty() ? std::string("made from the read with no replay") : fromRead)]++;
    // The measure: one verdict a tag - step (1)'s, else classBefore's or the wanted ids' reason, as "before the replay" says it.
    const std::string why = fromRead != "-" ? fromRead : !substitute_ || p_.patternUses_ ? std::string("not under -templates=subst") : met.empty() ? before : met;
    const std::string verdict = fromRead.empty() ? std::string("made from the read with no replay")
                              : fromRead.compare(0, 7, "beside:") == 0 ? std::string("made from the read, the replay beside under -check=templates")
                              : why.compare(0, 9, "replayed:") == 0 ? why : "replayed: " + why;
    if (!specializationCensus_.insert(std::make_pair(tag, verdict)).second) specializationAgain_++;

    if (!made->isStructOrUnion())
        p_.src_.fail(pos, "'" + decl.name + "' is not a class template");
    p_.lookup_.declareTypeName(tag, made);
    // M8.3 slice 3a: the class the read laid, under the binding, held against the one replayed; the replay's is the program's.
    if (substitute_ && !p_.patternUses_ && !readless) {
        Substituted s;
        s.values = useValues, s.packs = early.packs;
        if (ahead != nullptr) readStands(start, ahead, &s);
        const std::string shape = classShape(start, useParams, useBinding, &s, &early);
        Substituted laidAs = s;
        readStands(start, made, &laidAs);
        std::string held = shape.empty() && checkBodies_ ? classLaid(readClass_.at(start), laidAs, made) : shape;
        if (held == "equal") held = staticsHeld(start, decl, tag, s, made, useParams, useBinding, useValues);
        // Its member functions' symbols, the replay's for the read's: held under the check, kept for its bodies' records either way.
        const std::string members = held.empty() || held == "equal" ? classMembers(start, s, made, tag, fnFrom, &readSymbol_) : held;
        if (held == "equal") held = members;
        classCensus_[!held.empty() ? held : "covered"]++;
        std::string skip;
        if (held.empty() || held == "equal") {      // the read class standing for the replay's, as classMembers holds it
            coveredClass_[tag] = s;
            readStands(start, made, &coveredClass_[tag]);
            coveredPick_[tag] = CoveredPick{ partial, which, fnFrom, p_.lookup_.functions_.size() };
            skip = classSkip(start, tag, bodies, decl.name, typedefsFrom);
            classCensus_["skip: " + skip]++;
            classCensus_["skip, member bodies: " + skip] += static_cast<int>(bodies.size());
        }
        // Step (1) decides before the replay: what it takes is what the skip takes after it, or the two are apart.
        const bool takes = before.compare(0, 18, "made from the read") == 0;
        classCensus_["before the replay: " + (takes || met.empty() ? before : met)]++;     // what the wanted ids met, if they stopped
        if (takes != (skip.compare(0, 18, "made from the read") == 0))
            classCensus_["differ: the class skip before the replay and after it: " + (takes ? skip : before)]++;
        classWhy_[tag] = held.empty() ? "covered" : held;
    }

    Parser::Specialization sp;
    sp.key = tag;
    sp.name = decl.name;
    sp.fromPartial = partial;
    sp.params = useParams;
    sp.binding = useBinding;
    sp.values = useValues;
    // **A partial's pack has to be recorded too.** Held bodies are replayed later
    // from this record, and one saying `Tuple<Rest...>` needs Rest as it was. Left
    // empty, `Tuple<char,long>::tail` returned `Tuple<long> &` and said `Tuple<> &`.
    sp.packs = partial ? usePacks : packs;
    sp.start = decl.afterParams;
    sp.pos = pos;
    sp.isClass = true;
    sp.bodies = bodies;
    // Its member bodies, replayed later, ask from one deeper than the body that asked for the class.
    sp.depth = p_.instantiationDepth_ + 1;
    refuseInstantiationDepth(decl.name, sp.depth, pos);
    specializations_.push_back(sp);
    noteMade(tag, logFrom, fnFrom);
    return made;
}

// A tag the read named over its parameters (`$T0`, `$P1`, `$read3`): a `$` that is no program closure's `$_0` or `$deduced_0`.
static bool overParameters(const std::string &tag) {
    for (std::size_t at = tag.find('$'); at != std::string::npos; at = tag.find('$', at + 1)) {
        std::size_t digits = at + 1;     // `f$2::S`: a program function's second local class of the name
        while (digits < tag.size() && std::isdigit(static_cast<unsigned char>(tag[digits]))) digits++;
        if (digits > at + 1 && tag.compare(digits, 2, "::") == 0) continue;
        if (tag.compare(at, 2, "$_") != 0 && tag.compare(at, 9, "$deduced_") != 0) return true;
    }
    return false;
}

// The kind of a type a signature names that the binding does not carry, for the class census.
static std::string uncarriedKind(const Type *e, const Type *read) {
    if (e->kind() == Kind::TemplateParam) return "a template parameter";
    if (e->kind() == Kind::DependentExpr) return "a dependent expression's type";
    if (e->isFunction()) return "a function type";
    if (e->kind() == Kind::DependentMember) {
        const Type *o = e->pointee()->unqualified();
        if (o == read || (o->isSpecialization() && o->templateName() == read->templateName())) return "a member type of its own class";
        return o->kind() == Kind::TemplateParam ? "a member type of a type parameter" : "a member type of another class over its parameters";
    }
    if (!e->isStructOrUnion()) return "another kind";
    if (e->dependentLayout()) return "a nested class laid over its parameters";
    if (!overParameters(e->tag())) return "a class template-id over dependent arguments";
    if (e->isSpecialization() && e->templateName() == read->templateName()) return "its own template under other arguments";
    return "a class template-id over its parameters the program had not declared";
}

// A class template-id over the parameters under `s`: the class the program declared before the replay (`early`'s), or null.
const Type *Templates::carriedId(const Substituted &s, const Type *e, const Substituted *early) const {
    if (early != nullptr) {
        for (std::size_t k = 0; k < early->from.size(); k++) if (early->from[k] == e) return early->to[k];
        return nullptr;
    }
    const Substitution declared = substitute(s, e, Declared);
    const Type *real = declared.carried() ? declared.type : nullptr;
    return real == nullptr || !real->isStructOrUnion() || p_.dependentType(real) || readIds_.count(real) != 0 || overParameters(real->tag()) ? nullptr : real;
}

// A class template-id the read named over its parameters: its own, or the one the read's end cleared (readIds_).
bool Templates::readId(const Type *e, std::string *name, std::vector<TemplateArg> *args) const {
    const std::map<const Type *, ReadId>::const_iterator k = readIds_.find(e);
    if (!e->isSpecialization() && k == readIds_.end()) return false;
    if (name != nullptr) *name = e->isSpecialization() ? e->templateName() : k->second.name;
    if (args != nullptr) *args = e->isSpecialization() ? e->templateArgs() : k->second.args;
    return true;
}

// Slice 3s: readId's, a template template parameter's stand-in `$TT<i>` named as the template `s` binds to it (as `templates_[C]`).
bool Templates::idUnder(const Substituted &s, const Type *e, std::string *name, std::vector<TemplateArg> *args) const {
    int tt = -1;
    if (!readId(e, name, args)) return false;
    for (std::size_t k = 0; args != nullptr && k < args->size(); k++) {     // 3t: `Holder<C, int>`, C an argument
        TemplateArg &a = (*args)[k];
        const int i = a.isTemplate && a.type != nullptr && a.type->kind() == Kind::TemplateParam ? static_cast<int>(a.type->length()) : -1;
        if (s.templates.count(i) != 0) a.type = p_.templateNameTypeOf(templates_.at(s.templates.at(i)));
    }
    if (!ttRefName(*name, &tt) || s.templates.count(tt) == 0) return true;
    *name = s.templates.at(tt);
    if (args == nullptr) return true;
    // 3t: the stand-in's list, laid by the bound template's own (`C<int>` over `template <class...> class C`) as templateArguments
    // lays it: each pack's members one argument, a pack parameter takes the rest, a missing one its default (defaultTemplateArgument,
    // the deduced path's, with the ones before it bound); false where a member stays a parameter.
    const TemplateDecl &d = templates_.at(*name);
    std::vector<TemplateArg> flat, out;
    for (std::size_t j = 0; j < args->size(); j++) {
        TemplateArg a = (*args)[j];
        if (!a.isPack) { flat.push_back(a); continue; }
        if (a.isTemplate || a.packIsValue || !argUnder(s, &a, false)) return false;
        for (const Type *m : a.pack) { TemplateArg one; one.type = m; flat.push_back(one); }
    }
    std::size_t k = 0;
    bool open = false;     // 3v: an argument still an id over the parameters (`C<C<T> >`'s inner), which earlyArgs finds pending
    std::vector<const Type *> binding(d.params.size(), nullptr);
    std::vector<long long> values(d.params.size(), 0);
    for (std::size_t q = 0; q < d.params.size(); q++) {
        const TemplateParam &p = d.params[q];
        TemplateArg a;
        if (p.isPack && (p.type != nullptr || p.isTemplate)) return false;
        for (a.isPack = p.isPack; p.isPack && k < flat.size(); k++) {
            if (!flat[k].isType || flat[k].isTemplate) return false;
            a.pack.push_back(substitute(s, flat[k].type).type);
        }
        if (!p.isPack && k < flat.size()) a = flat[k++];
        else if (!p.isPack) {
            if (open || !p_.defaultTemplateArgument(d, q, &binding, &values)) return false;
            countDefault(p, false);
            if (binding[q] == nullptr) return false;
            a.isType = p.type == nullptr, a.isTemplate = p.isTemplate, a.type = binding[q], a.value = values[q];
        }
        if (!a.isPack && (a.isTemplate != p.isTemplate || a.isType != (p.type == nullptr) || a.isParam || a.expr != nullptr || a.dependentValue))
            return false;
        binding[q] = a.isPack || a.isTemplate || !a.isType ? a.type : substitute(s, a.type).type, values[q] = a.isType ? 0 : a.value;
        const bool id = a.isType && binding[q] != nullptr && binding[q]->isStructOrUnion() && readId(binding[q], nullptr, nullptr) &&
                        overParameters(binding[q]->tag());
        open = open || (id && p_.dependentType(binding[q]));
        if (!a.isPack && !a.isTemplate && (binding[q] == nullptr || (p_.dependentType(binding[q]) && !id))) return false;
        out.push_back(a);
    }
    if (k != flat.size()) return false;
    *args = out;
    return true;
}

// Slice 3t: an alias template whose type-id is a class template's id over the alias's type parameters in order (`using A = B<T>;`):
// that template, whose specialization the replay's `C<T>` reaches through the alias; end() for any other alias.
std::map<std::string, TemplateDecl>::const_iterator Templates::aliasedClass(const TemplateDecl &a) const {
    const std::size_t n = a.params.size();
    if (a.aliasOf.empty()) return templates_.end();     // the parser's record of the type-id's shape
    const std::map<std::string, TemplateDecl>::const_iterator c = p_.findTemplate(a.aliasOf);
    if (c == templates_.end() || !c->second.isClass || c->second.isAlias || c->second.ttParam >= 0 || c->first != c->second.name ||
        c->second.params.size() != n)
        return templates_.end();
    for (std::size_t q = 0; q < n; q++)
        if (a.params[q].isPack || a.params[q].isTemplate || a.params[q].type != nullptr || c->second.params[q].isPack || c->second.params[q].isTemplate ||
            c->second.params[q].type != nullptr)
            return templates_.end();
    return c;
}

// An id over the parameters the program had not declared, its arguments under `s`: of another template's type parameters alone,
// each argument a type the binding carries (no class the read named over its parameters); false where the door cannot make it.
// argsFirst: an argument that is such an id itself, carried or made first at Made by the id step, innermost first.
bool Templates::earlyArgs(const Substituted &s, const Type *e, const Type *read, std::string *name, std::vector<TemplateArg> *args, bool itself,
                          const std::vector<const Type *> *pending, bool base, bool argsFirst) const {
    std::string written;
    if (!idUnder(s, e, name, args) || !readId(e, &written, nullptr)) return false;
    const std::map<std::string, TemplateDecl>::const_iterator d = templates_.find(*name);
    const bool ownBase = base && !itself && *name == read->templateName();     // 3z: `Tuple<Rest...>`, made reading the head, as the replay
    if (d == templates_.end() || ((*name == read->templateName()) != itself && !ownBase) || d->second.isAlias || d->second.ttParam >= 0) return false;
    if (args->size() != d->second.params.size()) return false;
    for (std::size_t k = 0; k < args->size(); k++) {
        TemplateArg &a = (*args)[k];
        const TemplateParam &q = d->second.params[k];
        if (q.type != nullptr && !q.isPack && (argValued(s, &a) || (written != *name && writtenValue(a)))) continue;
        bool carried = !itself && q.isPack && a.isPack && !a.isTemplate && argUnder(s, &a, false);     // `X<Ts...>`: its members, as the replay lists them
        for (std::size_t m = 0; carried && m < a.pack.size(); m++) {
            const Type *u = a.pack[m]->unqualified();
            carried = !u->isFunction() && readIds_.count(u) == 0 && !(u->isStructOrUnion() && overParameters(u->tag()));
        }
        if (carried) continue;
        if (q.isTemplate && !q.isPack && a.isTemplate && a.type->isTemplateName()) continue;     // 3t: a class template, bound or written
        if (q.isPack || q.isTemplate || q.type != nullptr || !a.isType || a.isPack || a.isTemplate || a.expr != nullptr || a.isParam) return false;
        a.type = substitute(s, a.type).type;
        const Type *u = a.type;
        while (u->unqualified() != u || u->isPointer() || u->isReference() || u->isArray())
            u = u->unqualified() != u ? u->unqualified() : u->isReference() ? u->referent() : u->pointee();
        if (pending != nullptr && std::find(pending->begin(), pending->end(), u) != pending->end()) continue;     // made before it
        const Type *of = u->kind() == Kind::DependentMember ? u->pointee()->unqualified() : nullptr;     // `table::iterator`, table made first
        if (of != nullptr && pending != nullptr && std::find(pending->begin(), pending->end(), of) != pending->end()) continue;
        const Type *w = of != nullptr ? of : u;     // slice 3o: `remove_cv<T>::type`, its class
        std::string n;
        std::vector<TemplateArg> g;
        if (argsFirst && pending != nullptr && w != read && w->isStructOrUnion() && readId(w, nullptr, nullptr) &&
            (readIds_.count(w) != 0 || overParameters(w->tag())) && (carriedId(s, w, nullptr) != nullptr || earlyArgs(s, w, read, &n, &g, false, pending, false, true)))
            continue;
        if (p_.dependentType(a.type) || u->isFunction() || readIds_.count(u) != 0 || (u->isStructOrUnion() && overParameters(u->tag()))) return false;
    }
    return true;
}

// An id's argument ids the program declared under `s` (`__unordered_set_key<$T0>` in `__hash_table<...>`), mapped in `s`
// innermost first, so carriedId and a later classBefore find the id itself (argsWanted's carried half, kept past f781321d).
void Templates::argsCarried(Substituted *s, const Type *e, const Type *read, const Substituted *early) const {
    std::vector<TemplateArg> args;
    if (!readId(e, nullptr, &args)) return;
    for (const TemplateArg &a : args) {
        if (!a.isType || a.type == nullptr || a.isPack || a.isTemplate || a.expr != nullptr || a.isParam) continue;
        const Type *u = a.type;
        while (u->unqualified() != u || u->isPointer() || u->isReference() || u->isArray())
            u = u->unqualified() != u ? u->unqualified() : u->isReference() ? u->referent() : u->pointee();
        if (u->kind() == Kind::DependentMember) u = u->pointee()->unqualified();     // slice 3o: `remove_cv<T>::type`, its class first
        if (u == read || !u->isStructOrUnion() || substitute(*s, u).type != u || !readId(u, nullptr, nullptr)
            || (readIds_.count(u) == 0 && !overParameters(u->tag()))) continue;
        argsCarried(s, u, read, early);
        const Type *real = carriedId(*s, u, early);
        if (real != nullptr) s->from.push_back(u), s->to.push_back(real);
    }
}

// An id among the read's typedefs and signatures with the read class itself as an argument: made at Made once the tag is.
bool Templates::namesItself(std::size_t start) const {
    const std::map<std::size_t, std::vector<std::pair<std::string, const Type *> > >::const_iterator tds = readTypedefs_.find(start);
    const std::map<std::size_t, std::pair<std::string, std::vector<Signature> > >::const_iterator k = readMembers_.find(start);
    if (readClass_.count(start) == 0 || tds == readTypedefs_.end() || k == readMembers_.end()) return false;
    Substituted own;
    readStands(start, nullptr, &own);
    std::vector<const Type *> types;
    for (const std::pair<std::string, const Type *> &td : tds->second) types.push_back(td.second);
    for (const Signature &f : k->second.second) types.push_back(f.returns), types.insert(types.end(), f.params.begin(), f.params.end());
    for (const Type *t : types) {
        std::vector<TemplateArg> args;
        while (t != nullptr && (t->unqualified() != t || t->isPointer() || t->isReference() || t->isArray()))
            t = t->unqualified() != t ? t->unqualified() : t->isReference() ? t->referent() : t->pointee();
        if (t == nullptr || t == readClass_.at(start) || !readId(t, nullptr, &args)) continue;
        for (const TemplateArg &a : args) {
            const Type *u = a.isType && !a.isPack ? a.type : nullptr;
            while (u != nullptr && (u->unqualified() != u || u->isPointer() || u->isReference()))
                u = u->unqualified() != u ? u->unqualified() : u->isReference() ? u->referent() : u->pointee();
            if (u != nullptr && u->isStructOrUnion() && std::find(own.from.begin(), own.from.end(), u) != own.from.end()) return true;
        }
    }
    return false;
}

// `const T` (or volatile) anywhere in `t` with T bound to a reference: the read collapses it, the replay keeps the qualifier.
static bool cvOverReference(const Templates::Substituted &s, const Type *t) {
    if (t == nullptr) return false;
    if (t->unqualified() != t) {
        for (std::size_t k = 0; k < s.from.size(); k++) if (t->unqualified() == s.from[k] && s.to[k]->isReference()) return true;
        return cvOverReference(s, t->unqualified());
    }
    if (t->isPointer() || t->isArray()) return cvOverReference(s, t->pointee());
    if (t->isReference()) return cvOverReference(s, t->referent());
    if (!t->isFunction()) return false;
    for (std::size_t k = 0; k < t->params().size(); k++) if (cvOverReference(s, t->params()[k])) return true;
    return cvOverReference(s, t->returns());
}

// Slice 3a's shape: type parameters bound to scalars, to a class (boundClass's) or to a reference to either, and a read
// class of data members alone, each of a scalar type or a class the read did not name over its parameters.
std::string Templates::classShape(std::size_t start, const std::vector<TemplateParam> &params, const std::vector<const Type *> &binding, Substituted *s,
                                  const Substituted *early, std::vector<const Type *> *wanted) {
    // Slice 3f: a pack or template parameter its class names in member bodies alone (replayed by name, as instantiate's door
    // asks) is in its tag alone; a partial's scan from its record's bodyAt, past its written arguments (`is_function<R(A...)>`).
    std::vector<std::size_t> sized;
    std::map<std::size_t, std::size_t> heldBodies;     // 3R-k: each member function's body and mem-initialisers, as the read held them
    for (const MemberRecord &r : orderOf(start))
        if (r.bodyTo != 0) heldBodies[r.bodyFrom] = r.bodyTo;
    for (std::size_t t = start, depth = 0; t < p_.tokens_.size(); t++) {
        const std::map<std::size_t, std::size_t>::const_iterator held = depth == 1 ? heldBodies.find(t) : heldBodies.end();
        if (held != heldBodies.end()) { t = held->second - 1; continue; }
        const Token &n = p_.tokens_[t];
        if (n.is("{")) depth++;
        else if ((n.is("}") && --depth == 0) || (depth == 0 && n.is(";"))) break;
        // A pack expanded in a parameter list, `R(Args...)`, or a template-id's arguments, `X<Ts...>` (3R-k: as the parser read it).
        const bool expanded = p_.packExpanded_.count(t) != 0;
        // Slice 3q: or counted, `sizeof...(Ts)` (3R-k: as the parser read it), where the second scan finds a static's initialiser.
        const bool counted = p_.packCounted_.count(t) != 0;
        // Slices 3s, 3t: a template template parameter's id, `C<T>`, or an id's whole argument, `Holder<C, int>`, which idUnder
        // names as bound (3R-k: as the parser read them).
        const bool ttId = p_.templateNamed_.count(t) != 0;
        for (std::size_t q = 0; q < params.size(); q++)
            if ((params[q].isPack || params[q].isTemplate) && !params[q].name.empty() && n.text == params[q].name && !(params[q].isPack && expanded) &&
                !(params[q].isTemplate && !params[q].isPack && ttId)) {
                if (!(params[q].isPack && counted)) return "replayed: a pack or template parameter, bound by name";
                sized.push_back(t);
            }
    }
    // Slice 3e: a non-type parameter named in member bodies, replayed under the real values, or as a bound `[N]`, which the read
    // keeps as the parameter (Type::boundParam) and substituted lays under `s`'s values; anywhere else it replays by name.
    // Slice 3f: or in the primary's own id over its parameters in order (`V<N>`, `Box<T, N>`), the read class (readStands).
    const std::map<std::size_t, std::pair<std::string, std::vector<Signature> > >::const_iterator self = readMembers_.find(start);
    const std::string readTag = self != readMembers_.end() ? self->second.first : std::string();
    std::string ownKey = readTag.substr(0, readTag.find('<')) + "<";
    for (std::size_t q = 0; q < params.size(); q++) ownKey += (q > 0 ? "," : "") + std::string(params[q].type != nullptr ? "$P" : "$T") + std::to_string(q);
    const bool primary = readTag.find('<') != std::string::npos && readTag.compare(0, ownKey.size() + 6, ownKey + ">$read") == 0;
    const std::size_t colons = ownKey.rfind("::", ownKey.find('<')), nameAt = colons == std::string::npos ? 0 : colons + 2;
    const std::string ownName = ownKey.substr(nameAt, ownKey.find('<') - nameAt);
    const auto ownId = [&](std::size_t t) -> std::size_t {     // past the `>` of the own id at `t`, or `t`
        if (!primary || p_.tokens_[t].text != ownName || t + 1 + 2 * params.size() >= p_.tokens_.size() || !p_.tokens_[t + 1].is("<")) return t;
        for (std::size_t q = 0; q < params.size(); q++)
            if (p_.tokens_[t + 2 + 2 * q].text != params[q].name || !p_.tokens_[t + 3 + 2 * q].is(q + 1 < params.size() ? "," : ">")) return t;
        return t + 1 + 2 * params.size();
    };
    // `N` a non-type argument of a template-id as the parser read it (3R-k): whole (`V<N>`), a pack the whole list (slice 3ab,
    // `<Ns...>`), or one foldBound folds (3h, `V<N + 1>`), made by its value.
    const auto idArg = [&](std::size_t t) {
        for (std::map<std::size_t, std::size_t>::const_iterator a = p_.valueArgs_.upper_bound(t); a != p_.valueArgs_.begin(); ) {
            if ((--a)->first <= start) return false;
            if (t >= a->second) continue;
            std::size_t at = a->first;
            long long v = 0;
            return (a->first == t && (a->second == t + 1 || (a->second == t + 2 && p_.packExpanded_.count(t) != 0))) ||
                   (foldBound(p_.tokens_, &at, a->second, params, s->values, 0, &v) && at == a->second && v >= 0);
        }
        return false;
    };
    // Slices 3g and 3k, 3R-i: a data member's only bound (`T a[N + 1];`, into `s->bounds`) or a `static_assert`'s condition in the
    // class's own braces, each the read's node on its record folded by the kernel under the values.
    const std::map<std::size_t, const Type *>::const_iterator readAt = readClass_.find(start);
    std::map<std::string, long long> named;
    for (std::size_t q = 0; q < params.size() && q < s->values.size(); q++)
        if (params[q].type != nullptr) named[params[q].name] = s->values[q];
    const auto foldNode = [&](std::uint32_t node, long long *v) {
        if (node == 0 || readAt == readClass_.end()) return false;
        std::map<std::string, std::size_t> whys;     // the static census's whys are not this fold's
        whys.swap(staticWhy_);
        const bool ok = staticFolded(syntax::NodeId(node), readAt->second, *s, params, named, readTag + "::", v);
        whys.swap(staticWhy_);
        return ok;
    };
    const auto boundAt = [&](std::size_t t) {
        for (const MemberRecord &r : orderOf(start))
            for (const BoundPlace &b : r.bounds) {
                long long v = 0;
                if (t > b.open && t < b.close && foldNode(b.node, &v) && v > 0) {
                    s->bounds[b.name] = v;
                    return true;
                }
            }
        return false;
    };
    // Slice 3i: or in a static data member's initialiser in the class's own braces (`static const T value = v;`), which
    // staticsFromRead evaluates under the bound values and staticsHeld holds against the replay's; 3R-d: as the record placed it.
    const auto staticInit = [&](std::size_t t, std::size_t depth) {
        for (const MemberRecord &r : orderOf(start))
            for (const StaticPlace &p : r.placed)
                if (depth == 1 && p.end != 0 && t > p.after && t < p.end) return true;
        return false;
    };
    const auto assertAt = [&](std::size_t t) {     // the condition folds true, as the replay finds
        for (const MemberRecord &r : orderOf(start)) {
            long long v = 0;
            if (r.assertComma != 0 && t >= r.start && t < r.assertComma) return foldNode(r.assertCond, &v) && v != 0;
        }
        return false;
    };
    const auto assertWritten = [&](std::size_t t) {     // 3R-l: a `static_assert` member declaration begins at `t`, as read
        for (const MemberRecord &r : orderOf(start))
            if (r.start == t && r.assertWritten) return true;
        return false;
    };
    // Slice 3l: or in a member template's declaration, which templatesFromRead reads at its `template` under the values.
    std::vector<std::size_t> heads;
    for (const TemplateDecl *mt : templatesOf(readTag)) heads.push_back(mt->start);
    // Slice 3m: inside a plain member enumeration's braces (3R-e: its record's), which staticsFromRead declares from the record.
    const auto inEnum = [&](std::size_t t) {
        for (const MemberRecord &r : orderOf(start))
            if (r.enumPlain && t > r.enumAt && t < r.enumEnd) return true;
        return false;
    };
    // Slice 3n: in a class of no member function an enumerator over a parameter is read under the binding, and nothing reads the read's;
    // 3z: beside one, over a non-type parameter, which marks a body's read of it value-dependent (memberShape replays it); 3aa: a type one too.
    const std::map<std::size_t, std::pair<std::string, std::vector<Signature> > >::const_iterator own = readMembers_.find(start);
    const bool bare = own != readMembers_.end() && own->second.second.empty() && templatesOf(own->second.first).empty();
    // 3R-l step 9: the read's outline from its head, with the places the scan asks of no mark: a member template's head, a held
    // body, a `static_assert`. A token the outline leaves out is none of `{`, `}`, `;` or a name, which the scan asks.
    const std::map<std::size_t, ReadHead>::const_iterator readHead = readHeads_.find(start);
    if (readHead == readHeads_.end()) return "replayed: no class read at the declaration";
    std::map<std::size_t, const OutlineMark *> walk;
    const auto place = [&](std::size_t t) { if (walk.count(t) == 0) walk[t] = nullptr; };
    for (const OutlineMark &m : readHead->second.outline) walk[m.pos] = &m;
    for (const MemberRecord &r : orderOf(start)) {
        for (const OutlineMark &m : r.outline) walk[m.pos] = &m;
        if (r.assertWritten) place(r.start);
    }
    for (const std::size_t h : heads) place(h);
    for (const std::pair<const std::size_t, std::size_t> &h : heldBodies) place(h.first);
    std::size_t depth = 0, head = 0;
    for (std::map<std::size_t, const OutlineMark *>::const_iterator at = walk.lower_bound(start); at != walk.end(); ++at) {
        const std::size_t t = at->first;
        const OutlineMark *k = at->second;
        if (depth == 1 && std::find(heads.begin(), heads.end(), t) != heads.end()) head = 1;
        const std::map<std::size_t, std::size_t>::const_iterator held = depth == 1 ? heldBodies.find(t) : heldBodies.end();
        if (held != heldBodies.end()) { at = walk.lower_bound(held->second), --at, head = 0; continue; }     // 3R-k: as held
        if (k != nullptr && (k->what == '{' || k->what == 'b')) depth++;
        else if (k != nullptr && k->what == '}' && --depth == 0) break;
        if (k != nullptr && depth == 1 && (k->what == ';' || k->what == '}')) head = 0;
        if (head != 0) continue;
        if (ownId(t) != t) { at = walk.upper_bound(ownId(t)), --at; continue; }
        if (depth == 1 && assertWritten(t) && !assertAt(t)) return "replayed: a static_assert";
        if (std::find(sized.begin(), sized.end(), t) != sized.end() && !staticInit(t, depth) && !(bare && inEnum(t)))
            return "replayed: a pack or template parameter, bound by name";
        sized.erase(std::remove(sized.begin(), sized.end(), t), sized.end());
        if (bare && inEnum(t)) continue;
        const bool ident = k != nullptr && k->what == 'i';
        for (std::size_t q = 0; q < params.size() && ident && inEnum(t); q++)
            if (!params[q].name.empty() && k->text == params[q].name && params[q].isPack)
                return "replayed: a member enumeration naming a pack parameter, beside a member function";
        if (inEnum(t)) continue;
        for (std::size_t q = 0; q < params.size() && ident; q++)
            if (params[q].type != nullptr && !params[q].name.empty() && k->text == params[q].name &&
                !(k->boxed && q < s->values.size() && s->values[q] > 0) && !idArg(t) &&
                !(depth == 1 && boundAt(t)) && !staticInit(t, depth) && !(depth == 1 && assertAt(t)))
                return "replayed: a non-type parameter named outside its member bodies";
    }
    if (!sized.empty()) return "replayed: a pack or template parameter, bound by name";     // one the second scan did not reach
    const std::map<std::size_t, const Type *>::const_iterator r = readClass_.find(start);
    if (r == readClass_.end()) return "replayed: no class read at the declaration";
    const Type *read = r->second;
    if (!read->isStructOrUnion() || !read->isComplete()) return "replayed: the read made no complete class";
    for (const Type::BaseSpec &b : read->bases()) {     // one the read laid as the program's own class, by kind for the census
        const bool over = overParameters(b.type->tag()) || readIds_.count(b.type) != 0;     // slice 3o: one over them, mapped below
        const bool first = &b == &read->bases()[0] && b.written == 0 && b.type->polymorphic() && !b.type->hasVirtualBase();     // 3v: its table seeded
        if (b.isVirtual || !b.direct || (!over && !first && (b.type->polymorphic() || b.type->hasVirtualBase())))
            return std::string("replayed: a base: ") + (over ? "a class template-id over its parameters" : b.type->polymorphic() ?
                   "a polymorphic class" : "a virtual base");
    }
    const std::map<const Type *, std::vector<Parser::BaseToLay> >::const_iterator keptBases = p_.readBases_.find(read);
    if (read->dependentBase() && (keptBases == p_.readBases_.end() || !read->bases().empty()))
        return "replayed: a base named through a parameter, which the read laid out as nothing";
    for (std::size_t q = 0; read->dependentBase() && q < keptBases->second.size(); q++)
        if (keptBases->second[q].type == nullptr || !readId(keptBases->second[q].type, nullptr, nullptr))
            return "replayed: a base named through a parameter, which the read laid out as nothing";
    for (const MemberRecord &m : orderOf(start))     // the read skipped each; 3R-k: from the record, not the tokens
        if (read->dependentBase() && m.usingWritten) return "replayed: a using-declaration beside a base over its parameters";
    if (read->hasVptr()) {     // slice 3v: a polymorphic first base's table, each read virtual an override in a slot of it
        const std::map<std::string, std::vector<VSlot> > &tables = p_.classes_.vtables_;
        const std::map<std::string, std::vector<VSlot> >::const_iterator mine = tables.find(readTag),
            theirs = read->bases().empty() || !read->bases()[0].type->polymorphic() ? tables.end() : tables.find(read->bases()[0].type->tag());
        const bool table = read->bases().empty();     // slice 3w: a table of its own, which membersFromRead seeds from the read's
        if (read->hasVirtualBase() || self == readMembers_.end() || mine == tables.end() ||
            (!table && (theirs == tables.end() || mine->second.size() != theirs->second.size())))
            return "replayed: a virtual function";
        for (std::size_t i = 0; !table && i < mine->second.size(); i++)
            if (mine->second[i].pure && !theirs->second[i].pure) return "replayed: a virtual function";
        for (const Signature &f : self->second.second) {     // one the binding may make an override, which the read did not
            if (table) break;
            if (!f.implicit && f.name[0] == '~') return "replayed: a written destructor beside a polymorphic base";
            for (const VSlot &v : theirs->second)
                if (!f.isVirtual && !f.implicit && v.name == f.name) return "replayed: a member function a base's virtual of its name may take";
        }
    }
    for (std::size_t q = 0; q < binding.size() && q < params.size(); q++) {
        std::map<std::string, TemplateDecl>::const_iterator tt = params[q].isTemplate && !params[q].isPack && binding[q] != nullptr &&
            binding[q]->isTemplateName() ? p_.findTemplate(binding[q]->templateName()) : templates_.end();     // 3s: a class template, keyed by its name
        if (tt != templates_.end() && tt->second.isAlias) tt = aliasedClass(tt->second);     // 3t: or an alias naming one, as the replay reads it
        if (tt != templates_.end() && tt->second.isClass && !tt->second.isAlias && tt->second.ttParam < 0 && tt->first == tt->second.name)
            s->templates[static_cast<int>(q)] = tt->first;
        if (params[q].type != nullptr || params[q].isPack || params[q].isTemplate) continue;     // a value, or named nowhere (3f)
        const Type *u = binding[q] != nullptr ? binding[q]->unqualified() : nullptr;
        if (u == nullptr) return "replayed: a type parameter bound to no type";
        const Type *to = u->isReference() ? u->referent()->unqualified() : u;     // `T` bound to `U &`: substituted collapses
        const std::string cls = to->isStructOrUnion() ? boundClass(*to) : std::string(), ref = u->isReference() ? "a reference to " : "";
        const bool pending = to->kind() == Kind::Struct && !to->isComplete();     // completed where a member needs it, as the replay does
        if (to->isStructOrUnion() && ((!cls.empty() && !pending) || overParameters(to->tag())))
            return "replayed: a type parameter bound to " + ref + "a class: " + (cls.empty() ? std::string("one the read named over its parameters") : cls);
        const Type *element = to;     // void, `R(A)` and (3u) an array of scalars, `const char [7]`, substitute as written
        while (element->isArray()) element = element->pointee()->unqualified();
        if (!to->isScalar() && !to->isStructOrUnion() && !to->isVoid() && !to->isFunction() && !(to->isArray() && element->isScalar()))
            return std::string("replayed: a type parameter bound to ") + ref + (to->isReference() ? "a reference" :
                   to->isArray() ? "an array" : "a type that is no scalar, class, reference or array");
        s->from.push_back(p_.types_.templateParam(static_cast<int>(q)));
        s->to.push_back(binding[q]);
    }
    for (const MemberRecord &rec : orderOf(start))     // a bound over no value parameter, `unsigned char raw[sizeof(T)]`, folded under the types
        for (const BoundPlace &b : rec.bounds) {     // (not beside alignas, which the read lays as nothing)
            const Member *m = read->findMember(b.name);
            long long v = 0;
            if (!readHead->second.alignasRead && s->bounds.count(b.name) == 0 && m != nullptr && m->type->isArray() && m->type->length() == -1 && foldNode(b.node, &v) && v > 0)
                s->bounds[b.name] = v;
        }
    for (const MemberRecord &rec : orderOf(start))     // 3R-d: a static staticsFromRead defines from no node goes to the replay here
        for (const StaticPlace &p : rec.placed) {
            const Type::StaticMember *m = read->findStaticMember(p.name);
            const Type *t = m != nullptr ? substitute(*s, m->type).type : nullptr;
            if (t == nullptr || p_.dependentType(t)) continue;     // staticShape names it
            if (p.cx && p.init == 0) return "replayed: a constexpr static data member whose initialiser keeps no node (a braced list)";
            if (p.init != 0 && !p.cx && !t->isInteger()) return "replayed: a static const data member initialised in its class, of no integer type";
            if (p.init != 0 && p.cx && !t->isInteger() && !t->isFloating() && !t->unqualified()->isStructOrUnion())
                return "replayed: a constexpr static data member of a type the typed fold defines nothing of";
        }
    const std::string statics = staticShape(start, *s);
    if (!statics.empty()) return statics;
    std::size_t baseIds = 0;     // slice 3j: `Q : V<I>`, its class made first, as the replay makes it reading the head
    std::vector<const Type *> overBases;     // the kept ids, or (slice 3o) the bases the read laid as ids over its parameters
    for (std::size_t q = 0; read->dependentBase() && q < keptBases->second.size(); q++) overBases.push_back(keptBases->second[q].type);
    for (const Type::BaseSpec &b : read->bases())
        if (overParameters(b.type->tag()) || readIds_.count(b.type) != 0) overBases.push_back(b.type);
    for (const Type *u : overBases) {
        argsCarried(s, u, read, early);
        const Type *real = carriedId(*s, u, early);
        std::string name;
        std::vector<TemplateArg> args;
        if (real != nullptr && (real->kind() != Kind::Struct || !real->isComplete() || real->polymorphic() || real->hasVirtualBase() || real->isFinal()))
            return "replayed: a base over its parameters: a polymorphic, final, incomplete or union class, or one of a virtual base";
        if (real != nullptr) s->from.push_back(u), s->to.push_back(real);
        else if (wanted != nullptr && earlyArgs(*s, u, read, &name, &args, false, wanted, true, true))
            wanted->insert(wanted->begin() + static_cast<std::ptrdiff_t>(baseIds++), u);
        else return "replayed: a base: a class template-id over its parameters";
    }
    // A data member's place in the body: its name before `;`, `,`, `[` or `=`, as the read recorded it (3R-l); 0 where none is.
    const auto memberAt = [&](const std::string &n) -> std::size_t {
        for (const MemberRecord &r : orderOf(start))
            for (const std::pair<std::string, std::size_t> &d : r.dataNames)
                if (d.first == n) return d.second;
        return 0;
    };
    // A pointer (at any depth, through arrays) to the read class itself, or to the class readStands takes for it.
    const auto pointsAtOwn = [&](const Type *t) {
        bool pointer = false;
        for (t = t->unqualified(); t->isPointer() || t->isArray(); t = t->pointee()->unqualified()) pointer = pointer || t->isPointer();
        Substituted own;
        readStands(start, nullptr, &own);
        return pointer && std::find(own.from.begin(), own.from.end(), t) != own.from.end();
    };
    const auto ownEnum = [&](const Type *u) {     // slice 3r: a named member enumeration of its own, readStands maps it
        Substituted mapped;
        readStands(start, nullptr, &mapped);
        return std::find(mapped.from.begin(), mapped.from.end(), u) != mapped.from.end();
    };
    std::vector<std::size_t> dataAt;     // the data members that want ids, where the body declares them
    for (const Member &m : read->members()) {
        if (m.isBitField() || m.anonUnion != nullptr) return "replayed: a bit-field or an anonymous union";
        const Type *t = dataUnder(*s, m), *e = t;
        if (pointsAtOwn(m.type)) continue;     // `__hash_node *next`: a pointer, the made class once readStands maps it
        if (ownEnum(m.type->unqualified())) continue;     // slice 3r: `Kind kind`, likewise
        const Type *owner = m.type->unqualified()->kind() == Kind::DependentMember ? m.type->unqualified()->pointee()->unqualified() : nullptr;
        std::string on;     // 3s: `typename C<T>::type t`, its class made first, as the replay makes it reading the member
        std::vector<TemplateArg> oa;
        if (owner != nullptr && wanted != nullptr && p_.dependentType(t) && owner != read && readId(owner, nullptr, nullptr) &&
            (std::find(wanted->begin(), wanted->end(), owner) != wanted->end() || earlyArgs(*s, owner, read, &on, &oa, false, wanted))) {
            if (std::find(wanted->begin(), wanted->end(), owner) == wanted->end()) dataAt.push_back(memberAt(m.name)), wanted->push_back(owner);
            continue;
        }
        int tt = -1;     // 3s: a stand-in id another read laid first stays a specialization of `$TT<i>`, dependent until mapped below
        const Type *bare = t;
        while (bare->isArray() || bare->unqualified() != bare) bare = bare->isArray() ? bare->pointee() : bare->unqualified();
        const bool standIn = bare->isSpecialization() && ttRefName(bare->templateName(), &tt) && s->templates.count(tt) != 0;
        if (p_.dependentType(t) && !standIn) return "replayed: a data member of a type the binding does not carry";
        while (e->isArray()) e = e->pointee();
        if (!m.type->isReference() && e->isReference()) return "replayed: a data member the binding makes a reference";
        const Type *u = e->unqualified();
        const bool over = u->isStructOrUnion() && (readIds_.count(u) != 0 || overParameters(u->tag()));
        if (over && wanted != nullptr && std::find(wanted->begin(), wanted->end(), u) != wanted->end()) continue;
        if (over && u != read) argsCarried(s, u, read, early);
        const Type *real = over && u != read && readId(u, nullptr, nullptr) ? carriedId(*s, u, early) : nullptr;
        std::string name;     // `X<$T0> m`: the class the program declared under the binding, or one wanted, made first at Made
        std::vector<TemplateArg> args;
        if (real != nullptr) s->from.push_back(u), s->to.push_back(real), t = dataUnder(*s, m);
        else if (over) {
            if (wanted == nullptr || u == read || !readId(u, nullptr, nullptr) || !earlyArgs(*s, u, read, &name, &args, false, wanted, false, true))
                return "replayed: a data member of a class the read named over its parameters";
            dataAt.push_back(memberAt(m.name));     // where the replay makes them
            wanted->push_back(u);
            continue;
        }
        if (e->unqualified()->isEnumeration() && overParameters(e->unqualified()->tag()))
            return "replayed: a data member of a member enumeration the read named over its parameters";
        if (!t->isComplete()) return "replayed: a data member of an incomplete type";
    }
    for (const std::pair<const std::string, long long> &b : s->bounds) {     // each folded bound a data member's the read left open
        bool open = false;
        for (const Member &m : read->members()) open = open || (m.name == b.first && m.type->isArray() && m.type->length() == -1);
        if (!open) return "replayed: a non-type parameter named outside its member bodies";
    }
    const std::map<std::size_t, std::pair<std::string, std::vector<Signature> > >::const_iterator k = readMembers_.find(start);
    if (k == readMembers_.end()) return "replayed: no member functions kept from the read";
    const std::size_t dataIds = wanted != nullptr ? wanted->size() - baseIds : 0;     // the replay makes them in the body's order, not data first
    const std::map<std::size_t, std::vector<std::pair<std::string, const Type *> > >::const_iterator tds = readTypedefs_.find(start);
    std::size_t first = baseIds;     // a typedef's `X<$T0>` or `X<$T0>::m` wanted ahead of the members', as the replay reads the body
    for (std::size_t i = 0; tds != readTypedefs_.end() && i < tds->second.size(); i++) {
        if (cvOverReference(*s, tds->second[i].second)) return "replayed: a typedef's const over a parameter bound to a reference";
        const Type *e = substitute(*s, tds->second[i].second).type;
        while (e->isPointer() || e->isReference() || e->isArray()) e = e->isReference() ? e->referent() : e->pointee();
        e = e->unqualified();
        std::string name;
        std::vector<TemplateArg> args;
        const Type *of = e->kind() == Kind::DependentMember ? e->pointee()->unqualified() : nullptr;
        if (of != nullptr && wanted != nullptr && of != read && readId(of, nullptr, nullptr) && carriedId(*s, of, nullptr) == nullptr
            && earlyArgs(*s, of, read, &name, &args)) {
            wanted->insert(wanted->begin() + static_cast<std::ptrdiff_t>(first++), of);
            continue;
        }
        const bool id = e != read && (overParameters(e->tag()) || readIds_.count(e) != 0) && readId(e, nullptr, nullptr);
        if (id) argsCarried(s, e, read, early);
        const Type *real = id ? carriedId(*s, e, early) : nullptr;
        if (real != nullptr) s->from.push_back(e), s->to.push_back(real);
        else if (wanted != nullptr && id && earlyArgs(*s, e, read, &name, &args, false, wanted, false, true))
            wanted->insert(wanted->begin() + static_cast<std::ptrdiff_t>(first++), e);
    }
    // A signature declared before every data member wanting ids has its ids made ahead of theirs, one after them behind.
    const bool placed = std::find(dataAt.begin(), dataAt.end(), std::size_t(0)) == dataAt.end();
    const std::size_t dataLo = dataAt.empty() ? 0 : *std::min_element(dataAt.begin(), dataAt.end());
    const std::size_t dataHi = dataAt.empty() ? 0 : *std::max_element(dataAt.begin(), dataAt.end());
    std::size_t sigAt = first;
    for (const Signature &f : k->second.second) {
        std::vector<const Type *> types(1, f.returns);     // in the order the replay reads a declaration: its return type first
        types.insert(types.end(), f.params.begin(), f.params.end());
        const bool ahead = dataIds != 0 && placed && f.pos < dataLo, behind = dataIds == 0 || (placed && f.pos > dataHi);
        for (const Type *t : types) {
            if (cvOverReference(*s, t)) return "replayed: a signature's const over a parameter bound to a reference";
            const Type *e = substitute(*s, t).type;
            while (e->isPointer() || e->isReference() || e->isArray()) e = e->isReference() ? e->referent() : e->pointee();
            e = e->unqualified();
            // `X<$T0>::m` whose X<U> the program had not declared: X<U> wanted first, the member found once it is made.
            std::string name;
            std::vector<TemplateArg> args;
            const Type *of = e->kind() == Kind::DependentMember ? e->pointee()->unqualified() : nullptr;
            if (of != nullptr && wanted != nullptr && std::find(wanted->begin(), wanted->end(), of) != wanted->end()) continue;
            if (of != nullptr && wanted != nullptr && of != read && readId(of, nullptr, nullptr) && carriedId(*s, of, nullptr) == nullptr
                && earlyArgs(*s, of, read, &name, &args)) {
                if (!ahead && !behind) return "replayed: class template-ids made first for a data member and a member function's signature";
                wanted->insert(ahead ? wanted->begin() + static_cast<std::ptrdiff_t>(sigAt++) : wanted->end(), of);
                continue;
            }
            // A class the read named over its parameters (`initializer_list<$T0>`) stands for the one the program declared under
            // the binding before the replay; one it had not is no specialization once the read ends.
            const bool id = e != read && (overParameters(e->tag()) || readIds_.count(e) != 0) && readId(e, nullptr, nullptr);
            if (id) argsCarried(s, e, read, early);
            if (id && wanted != nullptr && std::find(wanted->begin(), wanted->end(), e) != wanted->end()) continue;     // 3z: a base made first
            const Type *real = id ? carriedId(*s, e, early) : nullptr;
            const bool own = real == nullptr && id && earlyArgs(*s, e, read, &name, &args, true);
            // Its own template under other arguments: made inside the class where the replay makes it (idsInside), the program's after.
            if (own && early == nullptr) continue;
            if (own) { const Substitution declared = substitute(*s, e, Declared); if (declared.carried()) real = declared.type; }
            if (real != nullptr) s->from.push_back(e), s->to.push_back(real);
            else if (wanted != nullptr && id && earlyArgs(*s, e, read, &name, &args, false, wanted, false, true)) {
                if (!ahead && !behind) return "replayed: class template-ids made first for a data member and a member function's signature";
                wanted->insert(ahead ? wanted->begin() + static_cast<std::ptrdiff_t>(sigAt++) : wanted->end(), e);
            }
            else if (e != read && (p_.dependentType(e) || readIds_.count(e) != 0 || (e->isStructOrUnion() && overParameters(e->tag()))))
                return "replayed: a member function's signature over a type the binding does not carry: " + uncarriedKind(e, read);
        }
    }
    return std::string();
}

// The made class's bases, laid by layBases as the parser lays them (classShape's: non-virtual, direct, a vptr only the first's):
// the read's, or (slice 3j) each base over the parameters the read kept (Parser::readBases_) under `s`; `seed` takes its table.
std::vector<Type::BaseSpec> Templates::basesUnder(const Type *read, const Substituted &s, BasesLaid *bases, const std::string &seed) const {
    std::vector<Type::BaseSpec> out = read->bases();
    std::vector<Parser::BaseToLay> order;
    const std::map<const Type *, std::vector<Parser::BaseToLay> >::const_iterator over = p_.readBases_.find(read);
    for (const Type::BaseSpec &b : out) order.push_back(Parser::BaseToLay{ substitute(s, b.type).type, b.access, static_cast<std::size_t>(b.written) });
    for (std::size_t q = 0; out.empty() && read->dependentBase() && over != p_.readBases_.end() && q < over->second.size(); q++)
        order.push_back(Parser::BaseToLay{ substitute(s, over->second[q].type).type, over->second[q].access, over->second[q].written });
    p_.layBases(order, nullptr, 0, seed, "struct", 0, bases);
    for (std::size_t q = 0; q < out.size(); q++) out[q].type = order[q].type, out[q].offset = bases->at[q];     // slice 3o: one over them
    for (std::size_t q = out.empty() ? 0 : order.size(); q < order.size(); q++)
        out.push_back(Type::BaseSpec(order[q].type, bases->at[q], order[q].access, false, true, static_cast<int>(order[q].written)));
    return out;
}

// The read class's data members under `s`, laid as the parser lays a class of no bit-field: its bases by layBases,
// the parser's own path, then its own members from that cursor, past an empty subobject of their type on Itanium.
void Templates::laidFromRead(const Type *read, const Substituted &s, ClassLaidOut *laid) const {
    Parser::BasesLaid bases;
    basesUnder(read, s, &bases);
    long long cursor = (bases.bitCursor + 7) / 8;
    int widest = bases.widest;
    std::size_t own = 0;     // the read's members of its own bases (a kept base over the parameters: none)
    for (const Type::BaseSpec &b : read->bases()) own += b.type->members().size();
    laid->members.swap(bases.members);
    laid->empties.swap(bases.empties);
    laid->endsZero = bases.endsZero, laid->leadsZero = bases.leadsZero;
    for (std::size_t i = own; i < read->members().size(); i++) {
        const Member &m = read->members()[i];
        const Type *t = dataUnder(s, m);
        const Type *slot = t->isReference() ? p_.types_.pointerTo(t->referent()) : t;
        const int a = slot->align(p_.target_);
        long long at = read->kind() == Kind::Union ? 0 : (cursor + a - 1) / a * a;
        const Type *element = slot;
        long long count = 1;
        while (element->isArray()) count *= element->length(), element = element->pointee();
        if (element->unqualified()->isStructOrUnion()) {
            laid->endsZero = element->unqualified()->endsWithZeroSized();
            const int each = element->size(p_.target_);
            for (bool clash = !p_.target_.microsoftNames() && read->kind() != Kind::Union; clash; ) {
                clash = false;
                for (long long k = 0; k < count && !clash; k++) clash = Parser::emptyClash(laid->empties, element, static_cast<int>(at + k * each));
                if (clash) at += a;
            }
            for (long long k = 0; k < count; k++) Parser::addEmpties(laid->empties, element, static_cast<int>(at + k * each));
        }
        cursor = std::max(cursor, at + slot->size(p_.target_));
        widest = std::max(widest, a);
        laid->members.push_back(m);
        laid->members.back().type = t;
        laid->members.back().offset = static_cast<int>(at);
    }
    if (read->polymorphic() && read->bases().empty()) {     // slice 3w: its own vptr in front, shifted as the class tail shifts
        const bool ms = p_.target_.microsoftNames();
        const int vptr = ms ? 8 : p_.pointerBytes(), shift = ms ? 8 : alignTo(vptr, widest);
        for (Member &m : laid->members) m.offset += shift;
        cursor += shift, widest = std::max(widest, vptr);
    }
    laid->totalBits = cursor * 8;
    laid->size = alignTo(static_cast<int>(std::max(cursor, bases.sizeFloor)), widest);
    laid->align = widest;
    if (laid->members.empty() && cursor == 0 && bases.sizeFloor == 0) laid->size = 1, laid->align = 1;
}

static bool nestedAt(const std::vector<std::pair<std::size_t, std::size_t> > &nested, std::size_t t, bool within = false);

// What a class made from the read cannot carry yet, by name: a pack, a member initialiser over a parameter, alignas, final.
std::string Templates::fromReadWhyNot(std::size_t start) const {
    const ReadHead &head = readHeads_.at(start);     // R3 3R-j: each answer as the read kept it
    if (head.pack != 0) return "replayed: under '#pragma pack'";
    const std::string &readTag = readMembers_.at(start).first;
    const Type *read = readClass_.at(start);
    for (const Member &m : read->members()) {     // slice 3q: one naming no parameter, read where the replay's is
        if (p_.memberInit_.count(readTag + "::" + m.name) == 0) continue;
        if (p_.hasConstructors(readTag)) return "replayed: a member initialiser beside a written constructor";
        if (p_.memberInitNamesParam_.count(readTag + "::" + m.name) != 0) return "replayed: a member initialiser naming a template parameter";
    }
    // A defaulted special is kept by the read's tag; each held body is a written member's.
    if (p_.defaulted_.count(readTag) != 0) return "replayed: a defaulted special member";
    std::map<std::string, bool> written;
    for (const Signature &f : readMembers_.at(start).second) {
        written[f.symbol] = !f.implicit;
    }
    for (const std::pair<Parser::PendingBody, std::string> &h : readBodies_.at(start))     // a nested class's: its own path's (3v)
        if (!written[h.second] && !nestedAt(nestedByPath(start), h.first.start, true)) return "replayed: a held body of no written member";
    if (head.alignasRead) return "replayed: alignas";
    if (read->isFinal()) return "replayed: a final class";
    return std::string();
}

// Step (1): the class `tag` made from the read under `s` with no replay - the parser's head for a specialization, then its
// completion tail (completeClass) over the read's members laid under the binding, in the scope a replay reads it in.
const Type *Templates::classFromRead(const TemplateDecl &decl, const std::string &tag, bool partial, std::size_t start,
                                     const std::vector<TemplateArg> &args, const Substituted &s, std::size_t pos,
                                     std::vector<Parser::PendingBody> *bodies,
                                     const std::vector<TemplateParam> &params, const std::vector<const Type *> &binding, const std::vector<long long> &values,
                                     const Type *enclosing) {
    const DoorAt madeDoor(this, "made class");     // D1: a class made from the read, and what it reads again
    const Type *read = readClass_.at(start);
    const Kind kind = partial ? Kind::Struct : read->kind();
    Type *type = p_.types_.structType(kind, tag);
    if (type->isComplete()) p_.src_.fail(pos, "struct " + tag + " is defined twice");
    if (enclosing != nullptr) {     // R3 3R-g: a nested class `tag::N`, as the parser's head names one in its class
        type->setLocalName(read->localName());
        type->setEnclosing(enclosing);
    } else {
        type->setLocalName(tag);
        type->setSpecialization(read->templateName(), args);
        type->setTemplateNamespace(decl.ns);
        p_.lookup_.declareTypeName(tag + "::" + read->templateName(), type);
    }
    type->setDeclaredClass(enclosing != nullptr ? read->declaredClass() : partial ? partialClassKey(decl, start) : decl.classKey);
    type->setBeingDefined();
    const std::string &readTag = readMembers_.at(start).first;
    for (const Member &m : read->members()) {     // slice 3q: its initialiser's tokens, read where the replay records them
        const std::map<std::string, std::size_t>::const_iterator init = p_.memberInit_.find(readTag + "::" + m.name);
        if (init != p_.memberInit_.end()) p_.memberInit_[tag + "::" + m.name] = init->second;
        if (p_.memberInitCopy_.count(readTag + "::" + m.name) != 0) p_.memberInitCopy_.insert(tag + "::" + m.name);
    }
    Parser::BasesLaid laidBases;
    for (const Type::BaseSpec &b : basesUnder(read, s, &laidBases, tag)) type->addBase(b.type, b.offset, b.access, b.isVirtual, b.direct, b.written);
    if (read->polymorphic()) type->setPolymorphic(true);     // slice 3v: a polymorphic base's, as the parser's class tail says,
    type->setPrimaryBase(read->primaryBase());                 // and Itanium's primary base, the one the read's body chose
    p_.lookup_.declareTypeName(p_.tagKey(kind == Kind::Union ? "union" : "struct", tag), type);
    Substituted own = s;     // a pointer to the class itself, or a typedef of it, is one to the class being made
    readStands(start, type, &own);
    for (const std::pair<std::string, const Type *> &td : readTypedefs_.at(start))     // step (2): as the replay declares them
        if (typedefLate(start, s, td) == 0) p_.lookup_.declareTypeName(tag + "::" + td.first, need(own, td.second).type);
    p_.lookup_.declareTypeName(tag, type);
    membersFromRead(start, tag, s, type, bodies, pos);
    staticsFromRead(start, decl, tag, s, type, type, params, binding, values, bodies);
    Substituted laidAs = s;     // slice 3r: its named member enumerations declared now
    readStands(start, type, &laidAs);
    ClassLaidOut laid;
    laidFromRead(read, laidAs, &laid);
    std::vector<const Type *> outerClasses;
    outerClasses.swap(p_.classStack_);
    const Type *outerCurrent = p_.currentClass_;
    p_.currentClass_ = nullptr;
    const bool wasDeferring = p_.deferSpecializationBodies_;
    p_.deferSpecializationBodies_ = true;
    p_.heldForSpecialization_.clear();
    const std::vector<std::string> outerStack = p_.namespaceStack_;
    p_.namespaceStack_ = Parser::namespacePathStack(decl.ns);
    p_.classStack_.push_back(type);     // the body's scope, as its member templates are declared in it
    templatesFromRead(start, tag, decl, params, binding, values, args, own);
    p_.classStack_.pop_back();
    const Type *made = p_.completeClass(type, tag, true, laid, pos);
    p_.namespaceStack_ = outerStack;
    p_.heldForSpecialization_.clear();
    p_.deferSpecializationBodies_ = wasDeferring;
    p_.currentClass_ = outerCurrent;
    p_.classStack_.swap(outerClasses);
    return made;
}

// A static data member's declarator in the class's own braces: the token after its name and bounds, 0 where none is; `cx`
// whether `constexpr` is written on its declaration, `name` its name's position.
std::size_t Templates::staticAt(std::size_t start, const std::string &n, bool *cx, std::size_t *name, std::uint32_t *init,
                                std::size_t *initTo) const {
    *cx = false;
    for (const MemberRecord &r : orderOf(start))     // R3 3R-b: as the read's order record took it
        for (const StaticPlace &p : r.placed)
            if (p.name == n) {
                if (init != nullptr) *init = p.init;
                if (initTo != nullptr) *initTo = p.initTo;
                *cx = p.cx, *name = p.namePos;
                return p.after;
            }
    return 0;
}

// R3 3R-d's census: the read's node for a static's initialiser folded under the binding, against what the replay just set on `owner`.
void Templates::staticAgainst(std::uint32_t init, const Type *owner, const std::string &n, const Substituted &s,
                              const std::vector<TemplateParam> &params, const std::vector<long long> &values, const std::string &enums) {
    const Type::StaticMember *m = owner->findStaticMember(n);
    if (m == nullptr) return;
    std::map<std::string, long long> named;     // `ratio<1, 3600000000000>`'s: no int holds it
    for (std::size_t q = 0; q < params.size() && q < values.size(); q++)
        if (params[q].type != nullptr) named[params[q].name] = values[q];
    long long v = 0;
    staticAsked_++;
    if (init == 0 || !m->type->isInteger()) staticAbsent_ += m->folded;     // a constexpr object's or floating node: no integer
    else if (!m->folded) staticDisagree_++, staticWhy_["~disagree: " + n + ", the replay's not folded"]++;
    else if (!staticFolded(syntax::NodeId(init), owner, s, params, named, enums, &v)) staticUnfolded_++;
    else if (v != m->value) staticDisagree_++, staticWhy_["~disagree: " + n + " " + std::to_string(v) + ", the replay's " + std::to_string(m->value)]++;
}

// Two constant objects leaf for leaf: the typed fold's and the replay's (ninth lane's census).
static bool sameObject(const ConstObject &a, const ConstObject &b) {
    if (a.size() != b.size()) return false;
    for (ConstObject::const_iterator i = a.begin(), j = b.begin(); i != a.end(); ++i, ++j)
        if (i->first != j->first || i->second.type != j->second.type || i->second.i != j->second.i || i->second.d != j->second.d) return false;
    return true;
}

// 3R-d: staticsFromRead's fold of a static's record before any re-read, its whys kept apart from the census's (`before:`).
bool Templates::staticBefore(std::uint32_t init, const Type *owner, const Substituted &s, const std::vector<TemplateParam> &params,
                             const std::vector<long long> &values, const std::string &enums, long long *out, std::size_t at,
                             long double *dout, ConstObject *oout) {
    std::map<std::string, long long> named;
    for (std::size_t q = 0; q < params.size() && q < values.size(); q++)
        if (params[q].type != nullptr) named[params[q].name] = values[q];
    std::map<std::string, std::size_t> whys;
    whys.swap(staticWhy_);
    beforeAsked_++;
    const bool ok = staticFolded(syntax::NodeId(init), owner, s, params, named, enums, out, at, dout, oout);
    beforeUnfolded_ += !ok;
    for (std::map<std::string, std::size_t>::const_iterator i = staticWhy_.begin(); i != staticWhy_.end(); ++i) whys["before: " + i->first] += i->second;
    whys.swap(staticWhy_);
    return ok;
}

// 3R-d: a static's initialiser by the constant evaluator over its read node typed under `s`, each value-dependent name of a
// non-type parameter at `named`'s value; false at any other dependent leaf (a `sizeof` of a parameter, another class's static).
bool Templates::staticFolded(syntax::NodeId init, const Type *owner, const Substituted &s, const std::vector<TemplateParam> &params,
                             const std::map<std::string, long long> &named, const std::string &enums, long long *out, std::size_t makeAt,
                             long double *dout, ConstObject *oout) {
    const syntax::Tree &st = p_.syntaxTree_;
    Bound under;
    under.s = s, under.folds = true;
    for (std::vector<syntax::NodeId> work(1, init); !work.empty(); ) {     // left to right: a made class in the re-read's order
        const syntax::NodeId id = work.back();
        const syntax::Node n = st.node(id);
        work.pop_back();
        const bool through = n.kind == syntax::Kind::Paren || n.kind == syntax::Kind::Unary || n.kind == syntax::Kind::Binary ||
                             n.kind == syntax::Kind::Conditional || n.kind == syntax::Kind::Cast || n.kind == syntax::Kind::Comma;
        for (std::uint32_t k = n.count; through && k > 0; k--) work.push_back(st.child(id, k - 1));
        const std::string &text = st.text(id);
        if (n.kind == syntax::Kind::Sizeof && text.compare(0, 9, "sizeof...") == 0) {     // a pack's size, the binding's
            std::string pack;
            for (std::size_t k = 9; k < text.size(); k++) pack += text[k] == '(' || text[k] == ')' || text[k] == ' ' ? std::string() : text.substr(k, 1);
            std::size_t q = 0;
            while (q < params.size() && !(params[q].isPack && params[q].name == pack)) q++;
            if (q >= params.size() || q >= s.packs.size()) return staticWhy_["a pack's size the binding does not hold"]++, false;
            under.values[id.v] = static_cast<std::size_t>(static_cast<long long>(s.packs[q].size()) + 2147483648LL);
            continue;
        }
        const bool sizeOf = n.kind == syntax::Kind::Sizeof && p_.sizeofTypes_.count(id.v) != 0;
        const std::unordered_map<std::uint32_t, Parser::Resolved>::const_iterator res = p_.resolutions_.find(id.v);
        const bool member = res != p_.resolutions_.end() && res->second.what == Parser::Resolved::StaticMember;     // unmarked: `size * 2`
        const bool marked = (n.marks & (syntax::ValueDependent | syntax::TypeDependent | syntax::DependentName | syntax::Unfound)) != 0;
        if (!sizeOf && !(n.kind == syntax::Kind::Name && member) && (!marked || (through && n.count != 0))) continue;
        const Type::StaticMember *own = n.kind == syntax::Kind::Name ? owner->findStaticMember(text) : nullptr;
        if (own != nullptr && own->folded) {     // one of the class's own, declared before this one in the walk's order
            under.values[id.v] = static_cast<std::size_t>(own->value + 2147483648LL);
            continue;
        }
        if (!sizeOf && !marked) continue;     // another class's static, named unqualified: its record's value
        const std::unordered_map<std::uint32_t, std::pair<const Type *, std::string> >::const_iterator c = p_.scopedStatics_.find(id.v);
        if (c != p_.scopedStatics_.end()) {     // `C<N>::v`: C the program's by its key (the census's), or made at the static (6th lane)
            const Substitution r = makeAt != 0 ? substitute(s, c->second.first, At{makeAt}) : substitute(s, c->second.first, Declared);
            const Type *u = r.carried() && r.type != nullptr ? r.type->unqualified() : nullptr;
            const Type::StaticMember *sm = u != nullptr && u->isStructOrUnion() ? u->findStaticMember(c->second.second) : nullptr;
            const std::unordered_map<std::string, std::size_t>::const_iterator ce =     // 3R-e: `same<T, int>::value` an enumerator
                sm == nullptr && u != nullptr ? p_.lookup_.enumIndex_.find(u->tag() + "::" + c->second.second) : p_.lookup_.enumIndex_.end();
            if (ce != p_.lookup_.enumIndex_.end() && !p_.lookup_.enums_[ce->second].valueDependent) {
                under.values[id.v] = static_cast<std::size_t>(p_.lookup_.enums_[ce->second].value + 2147483648LL);
                continue;
            }
            if (sm == nullptr || !sm->folded)
                return staticWhy_[std::string(u == nullptr ? "another class's static, its class not made: '" : sm == nullptr ?
                                  "another class's static it does not declare: '" : "another class's static, no constant: '") + text.substr(0, 40) + "'"]++, false;
            under.values[id.v] = static_cast<std::size_t>(sm->value + 2147483648LL);
            continue;
        }
        const std::unordered_map<std::uint32_t, const Type *>::const_iterator z = p_.sizeofTypes_.find(id.v);
        const Type *sized = z != p_.sizeofTypes_.end() ? substitute(s, z->second).type : nullptr;
        if (sized != nullptr && !p_.dependentType(sized) && sized->isComplete()) {     // `sizeof(T)` at T's size under `s`
            under.values[id.v] = static_cast<std::size_t>(sized->size(p_.target_) + 2147483648LL);
            continue;
        }
        const std::unordered_map<std::string, std::size_t>::const_iterator en =
            n.kind == syntax::Kind::Name ? p_.lookup_.enumIndex_.find(enums + text) : p_.lookup_.enumIndex_.end();
        if (en != p_.lookup_.enumIndex_.end() && !p_.lookup_.enums_[en->second].valueDependent) {     // the class's own, read before
            under.values[id.v] = static_cast<std::size_t>(p_.lookup_.enums_[en->second].value + 2147483648LL);
            continue;
        }
        const std::map<std::string, long long>::const_iterator q = n.kind == syntax::Kind::Name ? named.find(st.text(id)) : named.end();
        if (q == named.end()) return staticWhy_[std::string("a dependent ") + syntax::kindName(n.kind) + " '" + st.text(id).substr(0, 40) + "'"]++, false;
        under.values[id.v] = static_cast<std::size_t>(q->second + 2147483648LL);
    }
    bound_[" static"] = under;
    sema::Typer typer(p_);
    const sema::TypedId t = typer.typedUnder(init, " static");
    const char *why = nullptr;
    bool past53 = false, x87 = false;     // `dout`: a floating static's, refused where the Ast's layout would refuse it
    const bool ok = oout != nullptr ? p_.constant_.foldObject(typer.tree(), t, oout, &why)
                    : dout != nullptr ? p_.constant_.foldFloating(typer.tree(), t, dout, &past53, &x87, &why) && !past53 && !x87
                                      : p_.constant_.fold(typer.tree(), t, out, &why);
    bound_.erase(" static");
    if (!ok) staticWhy_[why != nullptr ? why : "the evaluator's no"]++;
    return ok;
}

// Work (1): what keeps a read static data member from being declared by staticsFromRead under `s`, by name; empty when nothing.
std::string Templates::staticShape(std::size_t start, const Substituted &s) const {
    const Type *read = readClass_.at(start);
    const auto names = [&](const std::string &n) {     // a template, whose use in an initialiser makes a class where it is evaluated
        if (templates_.count(n) != 0) return true;
        for (std::map<std::string, TemplateDecl>::const_iterator i = templates_.begin(); i != templates_.end(); ++i)
            if (i->first.size() > n.size() + 2 && i->first.compare(i->first.size() - n.size() - 2, n.size() + 2, "::" + n) == 0) return true;
        return false;
    };
    const std::size_t colon = read->templateName().rfind(':');
    const std::string own = read->templateName().substr(colon == std::string::npos ? 0 : colon + 1);
    // Another static data member's initialiser, or typedefLate's typedef: staticsFromRead reads each after this one, in order.
    const auto laterInOrder = [&](std::size_t t) {
        const std::map<std::size_t, std::vector<std::pair<std::string, const Type *> > >::const_iterator tds = readTypedefs_.find(start);
        for (std::size_t k = 0; tds != readTypedefs_.end() && k < tds->second.size(); k++)
            if (typedefLate(start, s, tds->second[k]) == t) return true;
        const MemberRecord *in = nullptr;     // 3R-l step 6: the record holding `t`; a non-constexpr static's `= v` sets its end
        for (const MemberRecord &r : orderOf(start)) in = r.start <= t ? &r : in;
        if (in == nullptr || in->placed.empty() || in->placed.front().cx) return false;
        for (const StaticPlace &p : in->placed)
            if (p.end != 0) return true;
        return false;
    };
    // Its ids are made where staticsFromRead evaluates it, after the wanted ids: the body's order while none is named after `k`.
    const auto namedLater = [&](std::size_t k) {     // 3R-l step 7: the read's outline of the body past `k`, not its tokens
        std::vector<const OutlineMark *> o;
        for (const MemberRecord &r : orderOf(start))
            for (const OutlineMark &m : r.outline)
                if (m.pos > k) o.push_back(&m);
        for (std::size_t depth = 1, t = 0; t < o.size(); t++) {
            const OutlineMark &w = *o[t];
            if (depth == 1 && w.what == 'b')
                for (std::size_t inner = 0; t < o.size(); t++) {     // a member function's body, replayed later by both doors
                    inner += o[t]->what == 'b' || o[t]->what == '{';
                    if (o[t]->what == '}' && --inner == 0) break;
                }
            else if (w.what == '{' || w.what == 'b') depth++;
            else if (w.what == '}' && --depth == 0) break;
            else if (depth == 1 && w.what == 's' && laterInOrder(w.pos)) {     // made in order where it is read
                while (t < o.size() && o[t]->what != ';') t++;
            }
            else if (w.what == 'i' && names(w.text) && !(w.text == own && !w.angle))     // its constructor
                return true;
        }
        return false;
    };
    for (const Type::StaticMember &m : read->staticMembers()) {
        bool cx = false;
        std::size_t name = 0, k = 0;
        const std::size_t at = staticAt(start, m.name, &cx, &name, nullptr, &k);
        if (at == 0) return "replayed: a static data member its class's braces do not declare by name";
        const Type *t = substitute(s, m.type).type, *e = t;
        if (p_.dependentType(t)) return "replayed: a static data member of a type the binding does not carry";
        while (e->isPointer() || e->isReference() || e->isArray()) e = e->isReference() ? e->referent() : e->pointee();
        e = e->unqualified();
        if (e == read || overParameters(e->tag()) || readIds_.count(e) != 0)
            return "replayed: a static data member of a class the read named over its parameters";
        bool named = false;     // 3R-l step 8: the identifiers of its `= v` or `{...}`, up to where logOutline ended it (`k`)
        for (const MemberRecord &r : orderOf(start))
            for (const OutlineMark &w : r.outline) named = named || (w.what == 'i' && w.pos >= at && w.pos < k && names(w.text));
        if (named && namedLater(k)) return "replayed: a static data member's initialiser naming a template, before another template named in its class";
    }
    bool other = false;
    for (const std::size_t e : enumsInOrder(start, &other)) {     // slice 3n: an enumerator's initialiser naming a template, the same order
        bool named = false;
        std::size_t close = static_cast<std::size_t>(-1);     // 3R-l step 8: the outline's first `}` past the `enum`
        for (const MemberRecord &r : orderOf(start))
            for (const OutlineMark &w : r.outline)
                if (w.pos >= e && w.pos < close) {
                    if (w.what == '}') close = w.pos;
                    else named = named || (w.what == 'i' && names(w.text));
                }
        if (named && namedLater(close)) return "replayed: a member enumeration naming a template, before another template named in its class";
    }
    return std::string();
}

// R3 3R-e: a plain member enumeration from its record `r`, each enumerator `within::a` folded from its node in order (a named one's
// type `within::E`, as enumSpecifier makes it); false, with nothing declared, where a value does not fold (the census says why).
bool Templates::enumFromRecord(const MemberRecord &r, const Type *owner, const Type *within, const Substituted &s,
                               const std::vector<TemplateParam> &params, const std::vector<long long> &values) {
    enumAsked_++;
    const std::string prefix = within->tag() + "::";
    std::map<std::string, long long> named;
    for (std::size_t q = 0; q < params.size() && q < values.size(); q++)
        if (params[q].type != nullptr) named[params[q].name] = values[q];
    std::vector<std::pair<std::string, std::size_t> > had;     // each key put, and what it held (npos: none)
    const std::size_t first = p_.lookup_.enums_.size();
    const auto put = [&](const std::string &key) {
        const std::unordered_map<std::string, std::size_t>::const_iterator was = p_.lookup_.enumIndex_.find(key);
        had.push_back(std::make_pair(key, was == p_.lookup_.enumIndex_.end() ? std::string::npos : was->second));
        p_.lookup_.enumIndex_[key] = p_.lookup_.enums_.size() - 1;
    };
    long long next = 0;
    for (const std::pair<std::string, std::uint32_t> &e : r.listed) {
        std::map<std::string, std::size_t> whys;
        whys.swap(staticWhy_);
        long long v = 0;
        const bool ok = e.second == 0 || staticFolded(syntax::NodeId(e.second), owner, s, params, named, prefix, &v, r.enumAt);
        whys.swap(staticWhy_);
        if (!ok) {
            for (std::map<std::string, std::size_t>::const_iterator i = whys.begin(); i != whys.end(); ++i) enumWhy_[i->first] += i->second;
            for (std::size_t k = had.size(); k-- > 0; )
                if (had[k].second == std::string::npos) p_.lookup_.enumIndex_.erase(had[k].first);
                else p_.lookup_.enumIndex_[had[k].first] = had[k].second;
            p_.lookup_.enums_.erase(p_.lookup_.enums_.begin() + static_cast<std::ptrdiff_t>(first), p_.lookup_.enums_.end());
            return false;
        }
        if (e.second != 0) next = p_.constant_.narrowTo(v, p_.types_.intType());
        p_.lookup_.enums_.push_back(EnumConst{ prefix + e.first, next, nullptr });
        put(prefix + e.first);
        next = next + 1;
    }
    if (r.enumTag.empty()) return true;
    Type *self = p_.types_.enumType(prefix + r.enumTag, Kind::Int);
    self->setDisplayTag(within->displayTag() + "::" + r.enumTag);
    self->setEnumScope(within);
    p_.lookup_.declareTypeName(p_.tagKey("enum", prefix + r.enumTag), self);
    self->setEnumDefined();
    for (std::size_t i = first; i < p_.lookup_.enums_.size(); i++) {     // C++11's `E::a` too, [dcl.enum]/11
        EnumConst &e = p_.lookup_.enums_[i];
        e.type = self;
        self->addEnumerator(e.name.substr(prefix.size()), e.value);
        p_.lookup_.enumIndex_[prefix + r.enumTag + "::" + e.name.substr(prefix.size())] = i;
    }
    return true;
}

// Work (1): the read's static data members declared on `owner` by the class body's own path (Parser::declareStaticMember), each at
// its name in the body under the binding and in `scope`'s braces, so an initialiser in the class is evaluated as the replay does.
void Templates::staticsFromRead(std::size_t start, const TemplateDecl &decl, const std::string &tag, const Substituted &s, Type *owner,
                                const Type *scope, const std::vector<TemplateParam> &params, const std::vector<const Type *> &binding,
                                const std::vector<long long> &values, std::vector<Parser::PendingBody> *bodies) {
    const std::vector<Type::StaticMember> &statics = readClass_.at(start)->staticMembers();
    std::vector<std::size_t> typedefs;     // typedefLate's, among the statics; held apart under the check (`owner` no `scope`)
    std::map<std::size_t, std::size_t> typedefOf;     // each one's record, by its token
    for (std::size_t k = 0; k < readTypedefs_.at(start).size(); k++)
        if (const std::size_t at = typedefLate(start, s, readTypedefs_.at(start)[k])) typedefs.push_back(at), typedefOf[at] = k;
    bool other = false;
    const std::vector<std::size_t> enums = enumsInOrder(start, &other);     // slice 3m: read in the body's order among the statics
    std::vector<std::pair<std::size_t, std::size_t> > nested;     // slice 3v: read where the class is made, not held apart (no bodies)
    if (bodies != nullptr) nested = nestedByPath(start);
    if (statics.empty() && typedefs.empty() && enums.empty() && nested.empty()) return;
    const std::size_t classEnd = readEnd_.at(start);     // the class's `}` as the read took it: its own held bodies lie before it
    std::vector<std::pair<std::size_t, std::size_t> > order;     // each one's token, its static's index (statics.size(): an enum, + 1 a typedef)
    for (std::size_t i = 0; i < statics.size(); i++) {
        bool cx = false;
        std::size_t name = 0;
        order.push_back(std::make_pair(staticAt(start, statics[i].name, &cx, &name), i));
    }
    for (const std::size_t e : enums) order.push_back(std::make_pair(e, statics.size()));
    for (const std::size_t t : typedefs) order.push_back(std::make_pair(t, statics.size() + 1));
    for (const std::pair<std::size_t, std::size_t> &n : nested) order.push_back(std::make_pair(n.first, statics.size() + 2));
    std::sort(order.begin(), order.end());
    const Type *enumScope = owner == scope || enums.empty() ? scope : p_.types_.structType(Kind::Struct, tag + "::$held");
    std::vector<Shadow> undo;
    const DoorAt staticsDoor(this, "made class: staticsFromRead");
    bindTemplateParameters(params, binding, values, s.packs.size() == params.size() ? s.packs : Packs(params.size()), &undo);
    const Parser::LocalsHidden hidden(&p_);
    const std::size_t resume = p_.at_, angle = p_.angleSplit_;
    std::vector<const Type *> outerClasses(1, scope);
    outerClasses.swap(p_.classStack_);
    const Type *outerCurrent = p_.currentClass_;
    p_.currentClass_ = nullptr;
    const std::vector<std::string> outerStack = p_.namespaceStack_;
    p_.namespaceStack_ = Parser::namespacePathStack(decl.ns);
    for (const std::pair<std::size_t, std::size_t> &o : order) {
        if (o.second == statics.size() + 2) {     // R3 3R-g: `struct N { ... };` made from its records under the class's binding,
            std::vector<Parser::PendingBody> outerPending;     // its bodies held with the class's
            outerPending.swap(p_.pendingBodies_);
            const std::map<std::size_t, const Type *>::const_iterator read = readClass_.find(o.first);
            std::size_t pos = 0;
            for (const MemberRecord &r : orderOf(start))
                for (std::size_t i = 0; i < r.nested.size() && i < r.nestedNames.size(); i++) if (r.nested[i].first == o.first) pos = r.nestedNames[i].second;
            if (read == readClass_.end()) p_.src_.fail(pos, "a nested class of a class template, its read keeping no record of it, is not supported yet");
            std::vector<Parser::PendingBody> mine;
            classFromRead(decl, tag + "::" + read->second->localName(), false, o.first, std::vector<TemplateArg>(), s, pos, &mine,
                          params, binding, values, owner);
            mine.insert(mine.end(), p_.pendingBodies_.begin(), p_.pendingBodies_.end());
            std::vector<Parser::PendingBody>::iterator at = bodies->end();     // 3ac: before the class's bodies after its `}`, the replay's order
            while (at != bodies->begin() && (at - 1)->start > o.first && (at - 1)->start < classEnd) --at;
            bodies->insert(at, mine.begin(), mine.end());
            p_.pendingBodies_.swap(outerPending);
            continue;
        }
        if (o.second == statics.size() + 1) {
            const std::pair<std::string, const Type *> &td = readTypedefs_.at(start)[typedefOf.at(o.first)];
            const Type *t = typedefRecord(start, s, scope, td.second, o.first);     // 3R-f: its classes made at its own place
            p_.lookup_.declareTypeName(tag + (owner == scope ? "::" : "::$held::") + td.first, t);
            continue;
        }
        if (o.second == statics.size()) {     // `enum [E] { ... }` from its record, its enumerators `tag::a` (`tag::$held::a`)
            for (const MemberRecord &r : orderOf(start))
                if (r.enumAt == o.first) enumFromRecord(r, owner, enumScope, s, params, values);
            continue;
        }
        const Type::StaticMember &m = statics[o.second];
        bool cx = false;
        std::size_t name = 0;
        std::uint32_t init = 0;
        const std::size_t after = staticAt(start, m.name, &cx, &name, &init);
        const Type *type = need(s, m.type).type;
        const std::string enumsAt = tag + (enumScope != scope ? "::$held::" : "::");
        long long v = 0;     // 3R-d: a `static const` integer its record folds is declared with that value, no re-read
        long double dv = 0;     // and a floating constexpr one by the typed fold (eighth lane), held against the replay's under the check
        ConstObject ov;
        if (init != 0 && type->isConst() && type->isInteger() && staticBefore(init, owner, s, params, values, enumsAt, &v, after)) {
            p_.declareStaticMember(tag, owner, Parser::Declared(m.name, type, name), m.access, m.isVolatile, m.isThreadLocal, cx, &v);
        } else if (init == 0 && !cx) {     // no `=` in the read: nothing to re-read
            p_.declareStaticMember(tag, owner, Parser::Declared(m.name, type, name), m.access, m.isVolatile, m.isThreadLocal, cx, nullptr, true);
        } else if (init != 0 && cx && type->isFloating() && staticBefore(init, owner, s, params, values, enumsAt, &v, after, &dv)) {
            const Type::StaticMember *had = scope != owner ? scope->findStaticMember(m.name) : nullptr;
            const Parser::StaticConst *sc = had != nullptr && typedStatics_.count(had->symbol) == 0 ? p_.findStaticConst(had->symbol) : nullptr;
            typedDefined_++, typedCompared_ += sc != nullptr && sc->dknown, typedDisagree_ += sc != nullptr && sc->dknown && sc->dvalue != dv;
            p_.declareStaticMember(tag, owner, Parser::Declared(m.name, type, name), m.access, m.isVolatile, m.isThreadLocal, cx, nullptr, false, &dv);
            typedStatics_.insert(owner->findStaticMember(m.name)->symbol);
        } else if (init != 0 && cx && type->unqualified()->isStructOrUnion() && staticBefore(init, owner, s, params, values, enumsAt, &v, after, nullptr, &ov)) {
            const Type::StaticMember *had = scope != owner ? scope->findStaticMember(m.name) : nullptr;     // ninth lane: `T(a, b)`'s object
            const std::map<std::string, ConstObject>::const_iterator ast = had != nullptr && typedStatics_.count(had->symbol) == 0
                ? p_.constant_.constObjects_.find(had->symbol) : p_.constant_.constObjects_.end();
            const bool compared = ast != p_.constant_.constObjects_.end();
            typedDefined_++, typedCompared_ += compared, typedDisagree_ += compared && !sameObject(ast->second, ov);
            p_.declareStaticMember(tag, owner, Parser::Declared(m.name, type, name), m.access, m.isVolatile, m.isThreadLocal, cx, nullptr, false, nullptr, &ov);
            typedStatics_.insert(owner->findStaticMember(m.name)->symbol);
        } else {
            astDefined_ += cx;
            p_.at_ = after;
            reentered("jump: a static data member");
            p_.declareStaticMember(tag, owner, Parser::Declared(m.name, type, name), m.access, m.isVolatile, m.isThreadLocal, cx);
        }
        staticAgainst(init, owner, m.name, s, params, values, enumsAt);
    }
    p_.namespaceStack_ = outerStack;
    p_.currentClass_ = outerCurrent;
    p_.classStack_.swap(outerClasses);
    p_.angleSplit_ = angle;
    p_.at_ = resume;
    unbindTemplateParameters(undo);
}

// R3 3R-f: a read typedef's record `read`, its pattern Type under `s` (the read class `scope`) at Made; the census names a failure.
const Type *Templates::typedefRecord(std::size_t start, const Substituted &s, const Type *scope, const Type *read, std::size_t at) {
    typedefAsked_++;
    Substituted own = s;
    readStands(start, scope, &own);
    const RecordLeaf statics(this, &own, at);     // the read class's own `num` through readStands' map, as `T::n` through `s`'s
    own.leaf = &statics;
    recordWritten_ = true;     // `ratio<R1::num * R2::num, ...>::type`'s class made at `at`, a written value kept
    const Substitution u = substitute(own, read, At{at});
    recordWritten_ = false;
    if (!u.carried()) typedefWhy_[std::string("uncarried: ") + u.why + (statics.why != nullptr ? std::string(" (") + statics.why + ")" : "") + " | " +
                                  (u.at != nullptr ? Parser::conversionSpelling(u.at).substr(0, 60) : std::string("?"))]++;
    return u.type;
}

// Under -check=templates: staticsFromRead's members on a class of their own, in the scope of `made`, held against the replay's.
std::string Templates::staticsHeld(std::size_t start, const TemplateDecl &decl, const std::string &tag, const Substituted &s, const Type *made,
                                   const std::vector<TemplateParam> &params, const std::vector<const Type *> &binding,
                                   const std::vector<long long> &values) {
    Type *mine = p_.types_.anonymousStruct(made->kind());
    const std::size_t enumsFrom = p_.lookup_.enums_.size();
    staticsFromRead(start, decl, tag, s, mine, made, params, binding, values);
    const std::string held = tag + "::$held::";
    for (std::size_t i = enumsFrom; i < p_.lookup_.enums_.size(); i++) {     // slice 3m: each enumerator against the replay's
        const EnumConst &e = p_.lookup_.enums_[i];
        if (e.name.compare(0, held.size(), held) != 0) continue;     // another scope's, declared by what an initialiser made
        const std::unordered_map<std::string, std::size_t>::const_iterator r =
            p_.lookup_.enumIndex_.find(tag + "::" + e.name.substr(std::min(held.size(), e.name.size())));
        if (r == p_.lookup_.enumIndex_.end()) return "differ: a member enumerator the replay does not declare";
        const Type *type = e.type;     // slice 3r: a named one's `tag::$held::E` stands for the replay's `tag::E`, of its kind
        if (type != nullptr && type->isEnumeration() && type->tag().compare(0, held.size(), held) == 0) {
            const Type *theirs = p_.lookup_.findTypedef(p_.tagKey("enum", tag + "::" + type->tag().substr(held.size())));
            if (theirs != nullptr && theirs->kind() == type->kind() && theirs->isScopedEnumeration() == type->isScopedEnumeration()) type = theirs;
        }
        if (p_.lookup_.enums_[r->second].value != e.value || p_.lookup_.enums_[r->second].type != type ||
            p_.lookup_.enums_[r->second].valueDependent != e.valueDependent)
            return "differ: a member enumerator's value or type";
    }
    const std::vector<Type::StaticMember> &a = mine->staticMembers(), &b = made->staticMembers();
    if (a.size() != b.size()) return "differ: the number of static data members";
    for (std::size_t i = 0; i < a.size(); i++) {
        if (a[i].name != b[i].name || a[i].type != b[i].type || a[i].access != b[i].access || a[i].symbol != b[i].symbol)
            return "differ: a static data member's name, type, access or symbol";
        if (a[i].folded != b[i].folded || a[i].value != b[i].value || a[i].isThreadLocal != b[i].isThreadLocal || a[i].isVolatile != b[i].isVolatile)
            return "differ: a static data member's value, thread_local or volatile";
    }
    for (const std::pair<std::string, const Type *> &td : readTypedefs_.at(start))
        if (typedefLate(start, s, td) != 0 && p_.lookup_.findTypedef(tag + "::$held::" + td.first) != p_.lookup_.findTypedef(tag + "::" + td.first))
            return "differ: a member typedef read by the class body's path";
    return "equal";
}

static std::string retagged(std::string w, const std::string &from, const std::string &to) {
    for (std::size_t at = w.find(from); at != std::string::npos; at = w.find(from, at + to.size())) w.replace(at, from.size(), to);
    return w;
}

// A read member function's name under the real tag; a conversion function's names its target under `s`, as operatorName files it.
std::string Templates::memberName(const Signature &a, const std::string &readTag, const std::string &tag, const Substituted &s) const {
    if (a.name == "operator " + Parser::conversionSpelling(a.returns)) return "operator " + Parser::conversionSpelling(substitute(s, a.returns).type);
    return retagged(a.name, readTag, tag);
}

// A held body's key under the real tag: retagged, or a conversion function's as memberName names it.
std::string Templates::bodyKey(std::size_t start, const std::pair<Parser::PendingBody, std::string> &h, const std::string &tag, const Substituted &s) const {
    const std::pair<std::string, std::vector<Signature> > &r = readMembers_.at(start);
    std::string key = retagged(h.first.key, r.first, tag);
    for (const Signature &a : r.second)
        if (a.symbol == h.second && memberName(a, r.first, tag, s) != retagged(a.name, r.first, tag)) key = tag + "::" + memberName(a, r.first, tag, s);
    return key;
}

// Its own template under other arguments that member `a` names, made through makeClass where the replay makes it reading `a`;
// asked under `ids` (classShape's map) and mapped ahead in `s`, where readStands may take a partial's `X<$T0>` for its own class.
void Templates::idsInside(std::size_t start, const Signature &a, std::size_t pos, Substituted *ids, Substituted *s) {
    std::vector<const Type *> types(1, a.returns);
    types.insert(types.end(), a.params.begin(), a.params.end());
    for (const Type *t : types) {
        const Type *e = need(*ids, t).type;
        while (e->isPointer() || e->isReference() || e->isArray()) e = e->isReference() ? e->referent() : e->pointee();
        e = e->unqualified();
        std::string name;
        std::vector<TemplateArg> args;
        if (substitute(*ids, e, Declared).carried() || !earlyArgs(*ids, e, readClass_.at(start), &name, &args, true)) continue;
        const Type *made = makeId(name, args, pos, nullptr);
        classCensus_["made inside the class, as its replay makes it: its own template under other arguments"]++;
        ids->from.push_back(e), ids->to.push_back(made);
        s->from.insert(s->from.begin(), e), s->to.insert(s->to.begin(), made);
    }
}

// Step (1): the read's written member functions declared under the real tag where the replay's class body declares them, and
// its held bodies keyed to them (classSkip's records); the implicit specials are completeClass's.
void Templates::membersFromRead(std::size_t start, const std::string &tag, Substituted s, const Type *made, std::vector<Parser::PendingBody> *bodies,
                                std::size_t pos) {
    Substituted ids = s;
    readStands(start, made, &s);
    const std::pair<std::string, std::vector<Signature> > &r = readMembers_.at(start);
    std::map<std::string, std::size_t> at;     // the read's symbol, its function here
    const bool own = made->polymorphic() && made->bases().empty();     // slice 3w: a table of its own, seeded from the read's
    if (own) p_.classes_.vtables_[tag] = p_.classes_.vtables_[r.first];
    std::vector<VSlot> none;
    for (const Signature &a : r.second) {
        if (a.implicit) continue;
        idsInside(start, a, pos, &ids, &s);
        Signature f = a;
        f.name = memberName(a, r.first, tag, s);
        f.owner = tag;
        f.returns = need(s, a.returns).type;
        f.params = need(s, a.params).types;
        f.written = need(s, a.written).types;
        f.symbol = memberSymbol(a, f.name, f, tag);
        if (p_.defaultArgs_.count(a.symbol) != 0)     // its defaults' tokens, kept by the read's symbol as declareMember keeps them
            p_.defaultArgs_[f.symbol] = p_.defaultArgs_.at(a.symbol), p_.defaultArgNamespace_[f.symbol] = p_.defaultArgNamespace_[a.symbol];
        f.defined = f.used = false;
        if (p_.constant_.constexprCtorSymbols_.count(a.symbol) != 0) p_.constant_.constexprCtorSymbols_.insert(f.symbol);     // 3y: as declared
        const std::string key = f.name == tag ? Parser::constructorKey(tag) : f.name[0] == '~' ? Parser::destructorKey(tag) : tag + "::" + f.name;
        at[a.symbol] = p_.lookup_.functions_.size();
        p_.lookup_.functionIndex_[key].push_back(p_.lookup_.functions_.size());
        p_.lookup_.functions_.push_back(f);
        if (!f.isVirtual) continue;
        const std::vector<VSlot> &readSlots = p_.classes_.vtables_[r.first];     // slice 3v: the slot the read's override took,
        std::vector<VSlot> &slots = p_.classes_.vtables_[tag];                     // in the table layBases seeded from the base
        for (std::size_t i = 0; i < readSlots.size() && i < slots.size(); i++)
            if (readSlots[i].symbol == a.symbol) slots[i].symbol = f.symbol, slots[i].pure = false, slots[i].returns = f.returns;
    }
    for (VSlot &v : own ? p_.classes_.vtables_[tag] : none) {     // each slot's signature under `s`, a deleting destructor this tag's
        v.params = need(s, v.params).types;
        if (v.returns != nullptr) v.returns = need(s, v.returns).type;
        if (v.name == "~$deleting" || (v.name == "~" && p_.target_.microsoftNames())) v.symbol = p_.linkage_.deletingDestructorSymbol(tag);
    }
    for (const std::pair<Parser::PendingBody, std::string> &h : readBodies_.at(start)) {
        if (nestedAt(nestedByPath(start), h.first.start, true)) continue;     // staticsFromRead's, by the nested class's path
        bodies->push_back(h.first);
        bodies->back().key = bodyKey(start, h, tag, s);
        bodies->back().tag = retagged(h.first.tag, r.first, tag);
        bodies->back().which = at.at(h.second);
    }
}

// The member templates the body of class `tag` declared at its own level, in the body's order (each one's `template`).
std::vector<const TemplateDecl *> Templates::templatesOf(const std::string &tag) const {
    std::vector<const TemplateDecl *> out;
    for (std::map<std::string, std::vector<TemplateDecl> >::const_iterator m = memberTemplates_.lower_bound(tag + "::");
         m != memberTemplates_.end() && m->first.compare(0, tag.size() + 2, tag + "::") == 0; ++m)
        for (const TemplateDecl &t : m->second) if (t.ownerTag == tag) out.push_back(&t);
    std::sort(out.begin(), out.end(), [](const TemplateDecl *a, const TemplateDecl *b) { return a->start < b->start; });
    return out;
}

// R3 3R-h: `mt`, read in the class's read, as the class body's path declares it under `tag`: its pattern's class layer substituted
// by `s` (its own parameters, after the class's, back to themselves), the class's binding recorded on it as memberTemplate does.
const char *Templates::templateUnder(const TemplateDecl &mt, const std::string &tag, const Substituted &s, const std::vector<TemplateParam> &params,
                                     const std::vector<const Type *> &binding, const std::vector<long long> &values, TemplateDecl *out,
                                     std::string *shape) const {
    if (!mt.layered || mt.classParams.size() != params.size()) return "its pattern not read in two layers";
    for (const TemplateParam &p : mt.params) {     // a value's type and a default as the replay reads them inside the class
        if (p.isTemplate) return "a template template parameter of its own";
        if (p.type != nullptr && (p.typeOf >= 0 || p_.dependentType(p.type))) return "a value parameter whose type names a parameter";
        if (p.defBegin != 0 && (p.defExpr != nullptr || p.defValued || (p.defPattern != nullptr && p.type != nullptr)))
            return "a default the class read read";
    }
    Substituted both = s;
    for (std::size_t k = 0; k < params.size(); k++)     // a value's literal type, as bindTemplateParameters gives it (paramType)
        both.valueTypes.push_back(params[k].type != nullptr && !params[k].isPack ? Parser::paramTypeIn(params[k], binding) : nullptr);
    for (std::size_t i = 0; i < mt.params.size(); i++) {
        both.from.push_back(p_.types_.templateParam(static_cast<int>(params.size() + i)));
        both.to.push_back(p_.types_.templateParam(static_cast<int>(i)));
    }
    const Substitution r = substitute(both, mt.pattern, Pattern);     // an id over its own parameters the shallow one the replay reads
    if (mt.pattern == nullptr) return "no pattern read";
    if (!r.carried() && shape != nullptr) *shape = std::string(r.why) + ": " + trialKind(r.at);     // the census's split, by the leaf
    if (!r.carried()) return r.why;     // the census counts the substitution's own reason
    *out = mt;
    out->pattern = r.type;
    for (TemplateParam &p : out->params)     // R5: a type default memberDefaultsRead read, its class layer substituted as the pattern's
        if (p.defPattern != nullptr && p.type == nullptr && !p.isTemplate) {
            const Substitution d = substitute(both, p.defPattern, Pattern);
            p.defPattern = d.carried() ? d.type : nullptr;
            if (!d.carried()) p.defUnread = d.why != nullptr ? d.why : "a member template's default whose class layer does not substitute";
        }
    out->layered = false;
    out->ownerTag = tag;
    if (mt.isConstructor) out->name = Parser::localOf(tag);
    out->ns = p_.namespacePrefix();
    out->classParams = params;
    out->classBinding = binding;
    out->classValues = values;
    out->classPacks.assign(params.size(), PackMembers());     // as bindTemplateParameters binds a class pack
    for (std::size_t k = 0; k < params.size(); k++)
        if (params[k].isPack && k < binding.size() && binding[k] != nullptr && binding[k]->kind() == Kind::TemplateParam) {
            out->classPacks[k] = PackMembers(std::vector<const Type *>(1, binding[k]));
            if (params[k].type != nullptr) out->classPacks[k].values.assign(1, 0);
        } else if (params[k].isPack && k < s.packs.size()) out->classPacks[k] = s.packs[k];
    return nullptr;
}

// Under the check: `a`, from the read, against `b`, the class body's path's; null when they agree.
const char *Templates::templateSame(const TemplateDecl &a, const TemplateDecl &b) {
    if (a.start != b.start || a.afterParams != b.afterParams || a.pos != b.pos || a.declaredAt != b.declaredAt || a.defined != b.defined)
        return "its place";
    if (a.name != b.name || a.ns != b.ns || a.ownerTag != b.ownerTag || a.ownerLocal != b.ownerLocal || a.memberAccess != b.memberAccess ||
        a.isConstructor != b.isConstructor || a.isExplicit != b.isExplicit || a.staticMember != b.staticMember || a.isMember != b.isMember)
        return "its name or kind";
    if (a.params.size() != b.params.size()) return "its parameters";
    for (std::size_t i = 0; i < a.params.size(); i++)
        if (a.params[i].name != b.params[i].name || a.params[i].isPack != b.params[i].isPack || a.params[i].pos != b.params[i].pos ||
            a.params[i].type != b.params[i].type || a.params[i].typeOf != b.params[i].typeOf || a.params[i].isTemplate != b.params[i].isTemplate)
            return "its parameters";
        else if (a.params[i].defBegin != b.params[i].defBegin || a.params[i].defEnd != b.params[i].defEnd ||
                 (a.params[i].defPattern != b.params[i].defPattern && (b.params[i].defPattern != nullptr || b.params[i].defUnread == nullptr)) ||     // R5: one the replay leaves to its use
                 a.params[i].defExpr != b.params[i].defExpr || a.params[i].defValued != b.params[i].defValued || a.params[i].defValue != b.params[i].defValue)
            return "its parameter's default";
    if (a.classParams.size() != b.classParams.size() || a.classBinding != b.classBinding || a.classValues != b.classValues) return "its class layer";
    for (std::size_t k = 0; k < a.classPacks.size() && k < b.classPacks.size(); k++)
        if (static_cast<const std::vector<const Type *> &>(a.classPacks[k]) != static_cast<const std::vector<const Type *> &>(b.classPacks[k]) ||
            a.classPacks[k].values != b.classPacks[k].values)
            return "its class pack";
    if (a.classPacks.size() != b.classPacks.size()) return "its class pack";
    if (a.pattern != b.pattern) return "its pattern";
    return nullptr;
}

// Work (1): the read's member templates declared under `tag` from their records, in the body's order (3R-h); one whose record
// does not carry is refused by name - the class body's path is not read again.
void Templates::templatesFromRead(std::size_t start, const std::string &tag, const TemplateDecl &decl, const std::vector<TemplateParam> &params,
                                  const std::vector<const Type *> &binding, const std::vector<long long> &values, const std::vector<TemplateArg> &,
                                  const Substituted &s) {
    for (const TemplateDecl *mt : templatesOf(readMembers_.at(start).first)) {
        TemplateDecl mine;
        std::string shape;
        Templates *const outer = patternMaker_;
        const std::size_t outerAt = patternAt_;     // a class made below makes its own and gives these back
        patternMaker_ = this, patternAt_ = mt->start;
        const char *const why = templateUnder(*mt, tag, s, params, binding, values, &mine, &shape);
        patternMaker_ = outer, patternAt_ = outerAt;
        templatesCensus_[why == nullptr ? "declared from the read" : shape.empty() ? why : shape.c_str()]++;
        if (why != nullptr)
            p_.src_.fail(mt->start, std::string("a member template of a class made from a template, where its declaration holds ") + why +
                                    ", is not supported yet");
        if (!mine.defined && !mine.classParams.empty()) p_.memberTemplateDefined(&mine, decl.name);
        memberTemplates_[tag + "::" + mine.name].push_back(mine);
    }
}

// The read's member templates held against those declared under `tag`, each as the replay records it; empty when they agree.
std::string Templates::templatesHeld(const std::string &readTag, const Substituted &s, const std::string &tag) const {
    const std::vector<const TemplateDecl *> mine = templatesOf(readTag), theirs = templatesOf(tag);
    if (mine.size() != theirs.size()) return "differ: the number of member templates";
    for (std::size_t i = 0; i < mine.size(); i++) {
        const TemplateDecl &a = *mine[i], &b = *theirs[i];
        if (a.start != b.start || a.afterParams != b.afterParams || (a.isConstructor ? Parser::localOf(tag) : a.name) != b.name ||
            a.isConstructor != b.isConstructor || a.isExplicit != b.isExplicit || a.staticMember != b.staticMember || a.defined != b.defined ||
            a.memberAccess != b.memberAccess || a.params.size() != b.params.size())
            return "differ: a member template's place, name or kind";
        if (a.classParams.size() != b.classParams.size() || a.classBinding.size() != b.classBinding.size() ||
            (s.values.empty() ? a.classValues : s.values) != b.classValues)     // the read's are stand-ins; `s` carries the binding's
            return "differ: a member template's class parameters";
        for (std::size_t k = 0; k < a.classBinding.size(); k++) {     // a pack's is the class's own binding, its members below
            const bool value = k < a.classParams.size() && a.classParams[k].type != nullptr && a.classBinding[k] != nullptr &&
                               a.classBinding[k]->kind() == Kind::TemplateParam;     // the read's pattern for N, its value held above
            if (k < b.classParams.size() && b.classParams[k].isPack) continue;
            const std::map<int, std::string>::const_iterator tt = s.templates.find(static_cast<int>(k));     // a template template one's
            if (k < a.classParams.size() && a.classParams[k].isTemplate && tt != s.templates.end()) {
                if (p_.templateNameTypeOf(templates_.at(tt->second)) != b.classBinding[k]) return "differ: a member template's class binding";
                continue;
            }
            if (value ? b.classBinding[k] != nullptr && b.classBinding[k]->kind() == Kind::TemplateParam : substitute(s, a.classBinding[k]).type != b.classBinding[k])
                return "differ: a member template's class binding";
        }
        for (std::size_t k = 0; k < b.classPacks.size() && k < b.classParams.size(); k++)     // what templatesFromRead binds
            if (b.classParams[k].isPack && (k >= s.packs.size() || static_cast<const std::vector<const Type *> &>(s.packs[k]) !=
                static_cast<const std::vector<const Type *> &>(b.classPacks[k]) || s.packs[k].values != b.classPacks[k].values))
                return "differ: a member template's class pack";
        TemplateDecl d;     // R3 3R-h: the one templatesFromRead declares, its namespace the replay's (the door's is the class's)
        const char *const why = templateUnder(a, tag, s, b.classParams, b.classBinding, b.classValues, &d);
        templatesCensus_[std::string("under the check: ") + (why != nullptr ? why : "declared from the read")]++;
        if (why != nullptr) continue;
        d.ns = b.ns;
        const char *const apart = templateSame(d, b);
        if (apart != nullptr) return std::string("differ: a member template from the read: ") + apart;
    }
    return std::string();
}

// The read's members laid under `s` (laidFromRead), held against `made`, the replay's.
std::string Templates::classLaid(const Type *read, const Substituted &s, const Type *made) const {
    if (!made->isComplete()) return "differ: the replay's class is incomplete";
    if (made->hasVptr() && !made->bases().empty() && !made->bases()[0].type->polymorphic()) return "differ: the replay's class has a vptr of its own";
    Parser::BasesLaid laidBases;
    const std::vector<Type::BaseSpec> mineBases = basesUnder(read, s, &laidBases);
    if (made->bases().size() != mineBases.size()) return "differ: the number of bases";
    if (made->primaryBase() != read->primaryBase() || made->polymorphic() != read->polymorphic()) return "differ: the primary base or polymorphism";
    for (std::size_t i = 0; i < made->bases().size(); i++) {
        const Type::BaseSpec &a = mineBases[i], &b = made->bases()[i];
        if (a.type != b.type || a.offset != b.offset || a.access != b.access || a.isVirtual != b.isVirtual || a.direct != b.direct || a.written != b.written)
            return "differ: a base's class, offset or access";
    }
    ClassLaidOut laid;
    laidFromRead(read, s, &laid);
    const bool noData = laid.members.empty() && laid.totalBits == 0;     // completeClass's data size and cl's flags from `laid`
    if (made->dataSize() != (noData ? 0 : laid.size) && made->dataSize() != static_cast<int>((laid.totalBits + 7) / 8)) return "differ: the data size";
    if (made->endsWithZeroSized() != (noData || laid.endsZero) || made->leadsWithZeroSized() != (noData || laid.leadsZero))
        return "differ: a zero-sized subobject at an end";
    const std::vector<Member> &mine = laid.members;
    const int size = laid.size, align = laid.align;
    const std::vector<Member> &theirs = made->members();
    if (mine.size() != theirs.size()) return "differ: the number of data members";
    for (std::size_t i = 0; i < mine.size(); i++) {
        if (mine[i].name != theirs[i].name) return "differ: a data member's name";
        if (mine[i].type != theirs[i].type) return "differ: a data member's type: " + mine[i].type->describe() + " for " + theirs[i].type->describe();
        if (mine[i].offset != theirs[i].offset) return "differ: a data member's offset";
        if (mine[i].access != theirs[i].access || mine[i].isMutable != theirs[i].isMutable || mine[i].isVolatile != theirs[i].isVolatile)
            return "differ: a data member's access, mutable or volatile";
    }
    if (size != made->size(p_.target_)) return "differ: the size";
    if (align != made->align(p_.target_)) return "differ: the alignment";
    return "equal";
}

// Slice 3b: the read's member functions under `s`, the read class standing for `made`, held against the replay's under `tag`.
std::string Templates::classMembers(std::size_t start, Substituted s, const Type *made, const std::string &tag, std::size_t fnFrom,
                                    std::map<std::string, std::string> *symbols, std::size_t fnTo) const {
    const std::map<std::size_t, std::pair<std::string, std::vector<Signature> > >::const_iterator r = readMembers_.find(start);
    if (r == readMembers_.end()) return "differ: no member functions kept from the read";
    // A data member of class type or a base over the parameters (slice 3o): completeClass's under the binding, not the read's.
    bool specials = !readClass_.at(start)->dependentBase();
    for (const Type::BaseSpec &b : readClass_.at(start)->bases()) specials = specials && !overParameters(b.type->tag()) && readIds_.count(b.type) == 0;
    for (const Member &m : readClass_.at(start)->members()) {
        const Type *e = substitute(s, m.type).type;
        while (e->isArray()) e = e->pointee();
        specials = specials && !e->unqualified()->isStructOrUnion();
    }
    readStands(start, made, &s);
    std::vector<const Signature *> theirs, mine;
    for (std::size_t f = fnFrom; f < p_.lookup_.functions_.size() && f < fnTo; f++)
        if (p_.lookup_.functions_[f].owner == tag && (specials || !p_.lookup_.functions_[f].implicit)) theirs.push_back(&p_.lookup_.functions_[f]);
    for (const Signature &a : r->second.second) if (specials || !a.implicit) mine.push_back(&a);
    const std::string &readTag = r->second.first;
    if (mine.size() != theirs.size()) return "differ: the number of member functions";
    for (std::size_t i = 0; i < mine.size(); i++) {
        const Signature &a = *mine[i], &b = *theirs[i];
        const std::string name = memberName(a, readTag, tag, s);
        if (name != b.name) return "differ: a member function's name: " + name + " for " + b.name;
        if (substitute(s, a.returns).type != b.returns || substitute(s, a.params).types.size() != b.params.size()) return "differ: a member function's return type or arity";
        if (substitute(s, a.params).types != b.params) return "differ: a member function's parameter type";
        if (a.variadic != b.variadic || a.constThis != b.constThis || a.access != b.access || a.isVirtual != b.isVirtual || a.isExplicit != b.isExplicit ||
            a.isStaticMember != b.isStaticMember || a.isNoexcept != b.isNoexcept || a.inlineBody != b.inlineBody || a.refThis != b.refThis)
            return "differ: a member function's qualifiers, access or kind";
        if (a.implicit != b.implicit) return "differ: which special members are implicit";
        if (memberSymbol(a, name, s, tag) != b.symbol) return "differ: a member function's symbol";
        const bool defaults = p_.defaultArgs_.count(a.symbol) != 0;
        if (defaults != (p_.defaultArgs_.count(b.symbol) != 0) || (defaults && (p_.defaultArgs_.at(a.symbol) != p_.defaultArgs_.at(b.symbol) ||
            p_.defaultArgNamespace_.at(a.symbol) != p_.defaultArgNamespace_.at(b.symbol))))
            return "differ: a member function's default arguments or the scope they are read in";
        (*symbols)[a.symbol] = b.symbol;
    }
    const std::string table = vtableHeld(readTag, tag, *symbols);
    if (!table.empty()) return table;
    const std::string templates = templatesHeld(readTag, s, tag);
    if (!templates.empty()) return templates;
    return "equal";
}

// Slice 3v: `tag`'s table held against the read's - each slot's name, purity and finality, its function the read's under `symbols`,
// a destructor's slot the class's own (registerDestructor's), an inherited entry the same; empty when they agree.
std::string Templates::vtableHeld(const std::string &readTag, const std::string &tag, const std::map<std::string, std::string> &symbols) const {
    const std::map<std::string, std::vector<VSlot> > &tables = p_.classes_.vtables_;
    const std::map<std::string, std::vector<VSlot> >::const_iterator mine = tables.find(readTag), theirs = tables.find(tag);
    const std::size_t n = mine == tables.end() ? 0 : mine->second.size();
    if (n != (theirs == tables.end() ? 0 : theirs->second.size())) return "differ: the number of vtable slots";
    const Signature *dtor = n == 0 ? nullptr : p_.destructorOf(p_.lookup_.findTypedef(tag));
    for (std::size_t i = 0; i < n; i++) {
        const VSlot &a = mine->second[i], &b = theirs->second[i];
        const std::map<std::string, std::string>::const_iterator to = symbols.find(a.symbol);
        const bool deleting = a.name == "~$deleting" || (a.name == "~" && p_.target_.microsoftNames());
        const std::string want = to != symbols.end() ? to->second : deleting ? p_.linkage_.deletingDestructorSymbol(tag)
                               : a.name == "~" && dtor != nullptr ? dtor->symbol : a.symbol;
        if (a.name != b.name || a.pure != b.pure || a.isFinal != b.isFinal || want != b.symbol) return "differ: a vtable slot: " + b.name;
    }
    return std::string();
}

// A read member function's name for the real tag from its signature under `s`, as the parser and Classes spell it on each ABI.
std::string Templates::memberSymbol(const Signature &a, const std::string &name, const Substituted &s, const std::string &tag) const {
    Signature under = a;
    under.params = substitute(s, a.params).types, under.returns = substitute(s, a.returns).type, under.written = substitute(s, a.written).types;
    return memberSymbol(a, name, under, tag);
}

// The same from `under`, the read's signature already under the binding (membersFromRead's, the types it declared).
std::string Templates::memberSymbol(const Signature &a, const std::string &name, const Signature &under, const std::string &tag) const {
    {
        const std::vector<const Type *> &params = under.params;
        const Type *fn = p_.types_.functionType(under.returns, params, a.variadic), *cls = p_.lookup_.findTypedef(tag);
        std::string symbol, why;
        if (!p_.target_.microsoftNames()) {
            if (name == tag) itaniumConstructorName(tag, cls, fn, true, &symbol, &why);
            else if (name[0] == '~') itaniumDestructorName(tag, cls, true, &symbol);
            else symbol = p_.linkage_.memberSymbol(tag, name, fn, a.access, a.constThis, a.refThis, a.pos, a.isVirtual, a.isStaticMember);
        } else {
            // The written parameters under the binding stand where manglingType reads them; Classes names an implicit one public.
            const std::vector<const Type *> keptWritten = p_.writtenParams_, keptFor = p_.writtenFor_;
            p_.writtenParams_ = under.written;
            p_.writtenFor_ = a.written.empty() ? std::vector<const Type *>() : params;
            const char code = a.isVirtual ? 'U' : a.implicit ? 'Q' : a.access == Access::Public ? 'Q' : a.access == Access::Protected ? 'I' : 'A';
            if (name == tag) microsoftConstructorName(tag, cls, p_.linkage_.manglingType(fn), code, &symbol, &why);
            else if (name[0] == '~') symbol = microsoftDestructorName(tag, cls, code);
            else if (a.implicit && name == "operator=") microsoftCopyAssignName(tag, cls, fn, 'Q', &symbol, &why);
            else symbol = p_.linkage_.memberSymbol(tag, name, fn, a.access, a.constThis, a.refThis, a.pos, a.isVirtual, a.isStaticMember);
            p_.writtenParams_ = keptWritten;
            p_.writtenFor_ = keptFor;
        }
        return symbol;
    }
}

// R3 3R-a: the read's order record of the class at `start` (none: an empty list).
const std::vector<MemberRecord> &Templates::orderOf(std::size_t start) const {
    static const std::vector<MemberRecord> none;
    const std::map<std::size_t, std::vector<MemberRecord> >::const_iterator o = readOrder_.find(start);
    return o == readOrder_.end() ? none : o->second;
}

// Whether a signature among `fs` names member enumeration `name`, through pointers, references and arrays.
static bool signaturesName(const std::vector<Signature> &fs, const std::string &name) {
    const std::string end = "::" + name;
    for (const Signature &f : fs) {
        std::vector<const Type *> types(f.params);
        types.push_back(f.returns);
        for (const Type *t : types) {
            while (t != nullptr && (t->isPointer() || t->isReference() || t->isArray())) t = t->isReference() ? t->referent() : t->pointee();
            const Type *u = t == nullptr ? nullptr : t->unqualified();
            if (u != nullptr && u->isEnumeration() && u->tag().size() > end.size() && u->tag().compare(u->tag().size() - end.size(), end.size(), end) == 0)
                return true;
        }
    }
    return false;
}

// What a class body declares at its own level beyond data members and member functions, by name, from the read's order record
// (3R-a: each declaration in turn, as classBeyond's scan met them); empty when nothing.
std::string Templates::beyondInOrder(std::size_t start) const {
    const std::vector<MemberRecord> &order = orderOf(start);
    bool other = false;
    enumsInOrder(start, &other);
    if (other) return "replayed: a member enumeration with a base or a declarator, or a named one not ended by its braces";
    const std::map<std::size_t, std::pair<std::string, std::vector<Signature> > >::const_iterator own = readMembers_.find(start);
    for (const MemberRecord &r : order)     // cx-m86c: a named one is made beside member functions whose signatures do not name it
        if (r.enumPlain && r.enumNamed && (own == readMembers_.end() || !templatesOf(own->second.first).empty() || signaturesName(own->second.second, r.enumTag)))
            return "replayed: a member enumeration with a name, beside a member function";
    const std::vector<std::pair<std::size_t, std::size_t> > nested = nestedByPath(start);
    for (const MemberRecord &r : order)     // a static_assert is classShape's: kept when its condition folds true under the values
        if (r.kind == MemberRecord::Using) return "replayed: a using-declaration";     // a member typedef or alias is the read's
        else if (r.kind == MemberRecord::Friend) return "replayed: a friend";
        else if (r.classKeyAt != static_cast<std::size_t>(-1) && !nestedAt(nested, r.classKeyAt)) return "replayed: a nested or elaborated class";
    return std::string();
}

// Slice 3m: each `enum { a = 15, b = is_same<T, int>::value };` (3r: or `enum E { ... };`) in the class's braces, by its `enum`, which
// staticsFromRead reads as the replay does; `*other` where any other member enumeration is written (3R-a: from the order record).
std::vector<std::size_t> Templates::enumsInOrder(std::size_t start, bool *other) const {
    std::vector<std::size_t> at;
    *other = false;
    for (const MemberRecord &r : orderOf(start)) {
        if (r.enumAt == static_cast<std::size_t>(-1)) continue;
        if (r.enumPlain) at.push_back(r.enumAt);
        if (!r.enumPlain || r.enumsOther) *other = true;
    }
    return at;
}

// Slice 3v: each `struct N { ... };` staticsFromRead reads by the class body's path, as the replay reads it, by its key and `}`: in a struct
// with no access label before it and no member template after it, N named nowhere else, no template in it (3ac: its members defined
// out of line, its static data members and enumerations are the same path's).
std::vector<std::pair<std::size_t, std::size_t> > Templates::nestedByPath(std::size_t start) const {
    std::vector<std::pair<std::size_t, std::size_t> > at;     // R3 3R-c: as the read's order record took them (Parser::logNested)
    for (const MemberRecord &r : orderOf(start)) at.insert(at.end(), r.nested.begin(), r.nested.end());
    return at;
}

// R3 3R-g: each of nestedByPath's classes in `order` keeps the read's records by its key - its read Type `readTag::N`, its functions,
// held bodies, typedefs and its own order record (Parser::nestedLogs_), and so on down the classes nested in it.
void Templates::keepNested(const std::vector<MemberRecord> &order, const std::string &readTag, std::map<std::size_t, std::vector<MemberRecord> > &logs,
                           const std::vector<std::pair<PendingBody, std::string> > &held, std::size_t functionsFrom, std::size_t typedefsFrom) {
    for (const MemberRecord &r : order)
        for (std::size_t i = 0; i < r.nested.size() && i < r.nestedNames.size(); i++) {
            const std::pair<std::size_t, std::size_t> &n = r.nested[i];
            const std::string &name = r.nestedNames[i].first, tag = readTag + "::" + name;
            const Type *read = p_.lookup_.findTypedef(p_.tagKey("struct", tag));
            if (read == nullptr || !read->isStructOrUnion() || read->tag() != tag) continue;     // the census's absent
            const std::size_t at = n.first + readShift_;
            readClass_[at] = read, readEnd_[at] = n.second;
            std::pair<std::string, std::vector<Signature> > &kept = readMembers_[at];
            kept.first = tag, kept.second.clear();
            for (std::size_t f = functionsFrom; f < p_.lookup_.functions_.size(); f++)
                if (p_.lookup_.functions_[f].owner == tag) kept.second.push_back(p_.lookup_.functions_[f]);
            std::vector<std::pair<PendingBody, std::string> > &mine = readBodies_[at];
            mine.clear();
            for (const std::pair<PendingBody, std::string> &h : held) if (h.first.start > n.first && h.first.start < n.second) mine.push_back(h);
            readTypedefs_[at] = memberTypedefs(tag, name, typedefsFrom);
            std::vector<MemberRecord> &own = readOrder_[at];
            own.swap(logs[n.first]);
            keepNested(own, tag, logs, mine, functionsFrom, typedefsFrom);
        }
}

// Whether token `t` is the key of one of nestedByPath's classes, or (within) inside one's braces.
static bool nestedAt(const std::vector<std::pair<std::size_t, std::size_t> > &nested, std::size_t t, bool within) {
    for (const std::pair<std::size_t, std::size_t> &n : nested)
        if (within ? t > n.first && t < n.second : t == n.first) return true;
    return false;
}

// Step (1)'s door, asked before any replay: the shape, nothing beyond data members and member functions, the read's records kept.
std::string Templates::classBefore(std::size_t start, const std::vector<TemplateParam> &params, const std::vector<const Type *> &binding,
                                   Substituted *early, std::vector<const Type *> *wanted) {
    Substituted &s = *early;
    // The body's member beyond first: under one, the wanted ids are not made, so a signature's refusal hides it.
    const std::string shape = classShape(start, params, binding, &s, nullptr, wanted), outside = beyondInOrder(start), beyond = outside.empty() ? shape : outside;
    if (!beyond.empty()) return beyond;
    const std::map<std::size_t, std::vector<std::pair<Parser::PendingBody, std::string> > >::const_iterator r = readBodies_.find(start);
    if (r == readBodies_.end() || readTypedefs_.count(start) == 0) return "replayed: no held member bodies kept from the read";
    const std::string carried = typedefsCarried(start, s, wanted);
    if (!carried.empty()) return carried;
    for (const Signature &f : readMembers_.at(start).second)
        if (!f.implicit || !r->second.empty()) return "made from the read: data members, member functions and held bodies";
    return "made from the read: data members and implicit special members alone";
}

// Step (2): each of the read's member typedefs and aliases names, under `s`, a type the binding carries; else why not.
std::string Templates::typedefsCarried(std::size_t start, const Substituted &s, std::vector<const Type *> *wanted) {
    for (const std::pair<std::string, const Type *> &td : readTypedefs_.at(start))
        if (!recordCarried(start, s, td.second, wanted) && typedefLate(start, s, td) == 0)     // else declared by staticsFromRead
            return "replayed: a member typedef or alias over a type the binding does not carry";
    return std::string();
}

// The class a typedef's record stops at under the kernel: its `at` past pointers, references and arrays, a member type's class.
static const Type *stopClass(const Templates::Substitution &u) {
    const Type *e = u.at;
    while (e != nullptr && (e->isPointer() || e->isReference() || e->isArray())) e = e->isReference() ? e->referent() : e->pointee();
    if (e != nullptr) e = e->unqualified();
    return e != nullptr && e->kind() == Kind::DependentMember ? e->pointee()->unqualified() : e;
}

// R3 3R-f: the read typedef's record under `s`, at Mapped: carried, the class itself, or one classShape wanted made first.
bool Templates::recordCarried(std::size_t start, const Substituted &s, const Type *read, const std::vector<const Type *> *wanted) const {
    const Substitution u = substitute(s, read);
    const Type *at = stopClass(u);
    return u.carried() || at == readClass_.at(start) || (wanted != nullptr && std::find(wanted->begin(), wanted->end(), at) != wanted->end());
}

// R3 3R-f: where staticsFromRead declares a typedef from its record among the statics: its place of one declarator, in a class of
// no written member function or member template, when the binding's values alone do not carry it; 0: the first declare's.
std::size_t Templates::typedefLate(std::size_t start, const Substituted &s, const std::pair<std::string, const Type *> &td) const {
    Substituted bare;     // the same answer at the door, in staticsFromRead and in the skip, whatever ids each one's `s` maps
    bare.values = s.values, bare.packs = s.packs, bare.templates = s.templates;
    const std::map<std::size_t, std::pair<std::string, std::vector<Signature> > >::const_iterator m = readMembers_.find(start);
    if (recordCarried(start, bare, td.second, nullptr) || m == readMembers_.end() || !templatesOf(m->second.first).empty()) return 0;
    for (const Signature &f : m->second.second)
        if (!f.implicit) return 0;
    for (const MemberRecord &r : orderOf(start))
        for (const TypedefPlace &p : r.typedefsAt)
            if (p.one && p.last == td.first) return p.at;
    return 0;
}

// Step 4's shape: a covered class made from the read lacks what its body declares beyond data members and member functions,
// and its held member bodies are the read's records under the real tag, each one's function the replay's by readSymbol_.
std::string Templates::classSkip(std::size_t start, const std::string &tag, const std::vector<Parser::PendingBody> &bodies,
                                 const std::string &name, std::size_t typedefsFrom) {
    const std::string beyond = beyondInOrder(start);
    if (!beyond.empty()) return beyond;
    const std::map<std::size_t, std::vector<std::pair<Parser::PendingBody, std::string> > >::const_iterator r = readBodies_.find(start);
    const std::map<std::size_t, std::pair<std::string, std::vector<Signature> > >::const_iterator m = readMembers_.find(start);
    if (r == readBodies_.end() || m == readMembers_.end() || readTypedefs_.count(start) == 0) return "differ: no held member bodies kept from the read";
    std::vector<std::pair<Parser::PendingBody, std::string> > reads;     // a nested class's, read by its path, are the replay's (3v)
    std::vector<Parser::PendingBody> replays;
    for (const std::pair<Parser::PendingBody, std::string> &h : r->second) if (!nestedAt(nestedByPath(start), h.first.start, true)) reads.push_back(h);
    for (const Parser::PendingBody &b : bodies) if (!nestedAt(nestedByPath(start), b.start, true)) replays.push_back(b);
    if (reads.size() != replays.size()) return "differ: the number of held member bodies";
    for (std::size_t i = 0; i < replays.size(); i++) {
        const Parser::PendingBody &a = reads[i].first, &b = replays[i];
        const std::string key = bodyKey(start, reads[i], tag, coveredClass_.at(tag)), owner = retagged(a.tag, m->second.first, tag);
        if (a.start != b.start || a.freeFunction != b.freeFunction || key != b.key || owner != b.tag || a.local != b.local)
            return "differ: a held member body's place, key, class or name";
        const std::map<std::string, std::string>::const_iterator f = readSymbol_.find(reads[i].second);
        if (b.which >= p_.lookup_.functions_.size() || f == readSymbol_.end() || f->second != p_.lookup_.functions_[b.which].symbol)
            return "differ: a held member body's function";
    }
    // Step (2): each member typedef or alias the read's under the binding, as the replay declared it under the real tag.
    const std::string carried = typedefsCarried(start, coveredClass_.at(tag));
    if (!carried.empty()) return carried;
    const std::vector<std::pair<std::string, const Type *> > &mine = readTypedefs_.at(start), theirs = memberTypedefs(tag, name, typedefsFrom);
    if (mine.size() != theirs.size()) return "differ: the number of member typedefs and aliases";
    for (std::size_t i = 0; i < mine.size(); i++)
        if (mine[i].first != theirs[i].first || (typedefLate(start, coveredClass_.at(tag), mine[i]) == 0 && substitute(coveredClass_.at(tag), mine[i].second).type != theirs[i].second))
            return "differ: a member typedef's or alias's name or type";
    return mine.empty() ? "made from the read: data members, member functions and held bodies alone"
                        : "made from the read: member typedefs or aliases beside them";
}

// The member typedefs and aliases declared under `owner` since `from`, in order: not its injected name, not a nested class.
std::vector<std::pair<std::string, const Type *> > Templates::memberTypedefs(const std::string &owner, const std::string &injected, std::size_t from) const {
    std::vector<std::pair<std::string, const Type *> > out;
    for (std::size_t i = from; i < p_.lookup_.typedefs_.size(); i++) {
        const std::string &key = p_.lookup_.typedefs_[i].name;
        if (key.compare(0, owner.size() + 2, owner + "::") != 0) continue;
        const std::string own = key.substr(owner.size() + 2);
        const Type *t = p_.lookup_.typedefs_[i].type;
        if (own == injected || own.find("::") != std::string::npos || ((t->isStructOrUnion() || t->isEnumeration()) && t->tag() == key)) continue;
        out.push_back(std::make_pair(own, t));
    }
    return out;
}

// Why a class's member bodies replay: its door's reason, or that no door under the binding made it.
std::string Templates::classWhy(const std::string &tag) const {
    const std::map<std::string, std::string>::const_iterator w = classWhy_.find(tag);
    return w == classWhy_.end() ? "not made at the class door" : w->second;
}

// The first n functions in the order the program would have declared them: a seated one just before the first declared after its ask.
std::vector<std::size_t> Templates::seatedOrder(std::size_t n) const {
    std::vector<std::pair<std::pair<std::size_t, int>, std::size_t> > keyed;
    for (std::size_t i = 0; i < n; i++) {
        const std::map<std::size_t, std::size_t>::const_iterator s = fnSeat_.find(i);
        keyed.push_back(std::make_pair(s == fnSeat_.end() ? std::make_pair(i, 1) : std::make_pair(s->second, 0), i));
    }
    std::sort(keyed.begin(), keyed.end());
    std::vector<std::size_t> order;
    for (std::size_t i = 0; i < keyed.size(); i++) order.push_back(keyed[i].second);
    return order;
}

// Whether an unqualified call `written` finds a member of class `c` or a base first ([class.member.lookup]), not a namespace's template.
bool Templates::classDeclares(const Type *c, const std::string &written) const {
    if (written.find_first_of(":<") != std::string::npos) return false;
    const std::string key = c->tag() + "::" + written;
    if (c->findMember(written) != nullptr || p_.lookup_.overloadsOf(key) != nullptr || memberTemplates_.count(key) != 0) return true;
    for (const Type::BaseSpec &b : c->bases()) if (classDeclares(b.type->unqualified(), written)) return true;
    return false;
}

// Made while a held class is: entered in the log, and seated by its key with what its own making logged before it.
// Step 2's census: a held member body of a covered class, the function path's shape test under the class's binding; `this` and
// the class's own members wait for the made class, so a body reaching them replays by name.
std::string Templates::memberShape(const Specialization cls, const PendingBody &body, const Substituted &given, Bound *made) {
    Substituted s = given;
    struct ShiftBack { std::size_t *at, was; ~ShiftBack() { *at = was; } } shiftBack = { &memberShift_, memberShift_ };
    memberShift_ = s.readShift;
    struct ClosureBack { const Type **at, *was; ~ClosureBack() { *at = was; } } closureBack = { &shapedClosure_, shapedClosure_ };
    shapedClosure_ = nullptr;
    const std::vector<TemplateParam> *const ownList = ownParams_;     // this body's alone, not a body its requests make
    ownParams_ = nullptr;
    for (const std::pair<const Type *, const Type *> &n : s.needed)
        if (n.second->tag() == body.tag && p_.closureRead_.count(n.first->tag()) != 0) shapedClosure_ = n.first;
    const std::map<std::size_t, syntax::NodeId>::const_iterator read = readBody_.find(readOf(body));
    if (read == readBody_.end()) return body.which == PendingBody::npos() ? "replayed: a member defined out of line" : "replayed: no body read at the declaration";
    if (body.freeFunction) return "replayed: a friend defined in its class";
    if (body.which >= p_.lookup_.functions_.size()) return "replayed: no overload of its own to key the binding by";
    if (replayed_.count(p_.lookup_.functions_[body.which].symbol) != 0)
        return replayCensus_["member: replayed: its made body is outside the lowering"]++, "replayed: its made body is outside the lowering";
    // A folded static the binding gives another value is typed by the made class's (Typer::typeNode) where the body reads it at run
    // time. Any constant the read folded - a case label, a sizeof, an enumerator, an array's bound, `Tag<N>::v` - may hold the read's
    // value, so that body replays.
    std::vector<std::string> apart;
    const Type *const readOwner = s.from.empty() ? nullptr : s.from.back()->unqualified();
    const Type *const madeOwner = s.to.empty() || s.to.back() == nullptr ? nullptr : s.to.back()->unqualified();
    for (std::size_t m = 0; readOwner != nullptr && readOwner->isStructOrUnion() && madeOwner != nullptr && madeOwner->isStructOrUnion() &&
                            m < readOwner->staticMembers().size(); m++) {
        const Type::StaticMember &mine = readOwner->staticMembers()[m];
        const Type::StaticMember *theirs = madeOwner->findStaticMember(mine.name);
        if (mine.folded && (theirs == nullptr || !theirs->folded || theirs->value != mine.value)) apart.push_back(mine.name);
    }
    const auto names = [&](const std::string &text) {
        for (const std::string &a : apart)
            for (std::size_t at = text.find(a); at != std::string::npos; at = text.find(a, at + 1))
                if ((at == 0 || !(std::isalnum(static_cast<unsigned char>(text[at - 1])) || text[at - 1] == '_')) &&
                    (at + a.size() == text.size() || !(std::isalnum(static_cast<unsigned char>(text[at + a.size()])) || text[at + a.size()] == '_')))
                    return true;
        return false;
    };
    bool valued = false;
    for (std::vector<syntax::NodeId> work(1, read->second); !work.empty(); ) {
        const syntax::NodeId id = work.back();
        work.pop_back();
        const syntax::Node n = p_.syntaxTree_.node(id);
        for (std::uint32_t c = 0; c < n.count; c++) work.push_back(p_.syntaxTree_.child(id, c));
        const std::unordered_map<std::uint32_t, Parser::Resolved>::const_iterator r = p_.resolutions_.find(id.v);
        const bool own = r != p_.resolutions_.end() && r->second.what == Parser::Resolved::StaticMember;
        if (own) {
            const std::string why = staticUnder(s, r->second.owner, r->second.symbol, r->second.serial == 1, r->second.isThreadLocal, id, made);
            if (!why.empty()) return "replayed: " + why;
        }
        if (!apart.empty()) {
            const std::unordered_map<std::uint32_t, Local>::const_iterator l = p_.declaredLocals_.find(id.v);
            // a `sizeof(T)` sizedUnder gives is folded again under the binding (Typer::recordDiffers), no value of the read's
            const bool folded = (p_.keywordValues_.count(id.v) != 0 && sizedUnder(s, id) == nullptr) || p_.caseFacts_.count(id.v) != 0 ||
                                (r != p_.resolutions_.end() && r->second.what == Parser::Resolved::Enumerator) ||
                                (l != p_.declaredLocals_.end() && l->second.type != nullptr && l->second.type->unqualified()->isArray()) ||
                                (!own && names(p_.syntaxTree_.text(id)));
            if (folded) return "replayed: a constant the read folded, in a class whose folded static the binding gives another value";
        }
        valued = valued || (n.marks & syntax::ValueDependent) != 0;
    }
    // cx-m86g: a value-dependent name the function door's way (valueShape), its class's non-type parameters each int, bool or
    // an enumeration (cx-m86r: the value typed as declared); a member template's own after the class's, each of a written type.
    Specialization held = cls;
    bool written = ownList != nullptr && s.values.size() == cls.params.size() + ownList->size() && cls.values.size() == cls.params.size();
    for (std::size_t q = 0; written && q < ownList->size(); q++) written = (*ownList)[q].typeOf < 0 && !(*ownList)[q].isPack;
    if (written) held.params.insert(held.params.end(), ownList->begin(), ownList->end()), held.values = s.values;
    std::size_t ints = 0;
    for (std::size_t q = 0; valued && q < held.params.size(); q++) {
        const Type *declared = held.params[q].type != nullptr && q < held.values.size() ? Parser::paramTypeIn(held.params[q], held.binding)->unqualified() : nullptr;
        ints += declared != nullptr && (declared == p_.types_.get(Kind::Int) || declared->isBool() || declared->isEnumeration()) ? 1 : 0;
    }
    std::size_t nonType = 0;
    for (const TemplateParam &q : held.params) nonType += q.type != nullptr ? 1 : 0;
    const std::string enums = valued && nonType == 0 ? enumeratorsUnder(read->second, cls.key, &made->values) : std::string();
    if (!enums.empty()) return "replayed: " + enums;
    if (valued && nonType != 0 && (ints == 0 || ints != nonType || s.values.size() != held.params.size()))
        return "replayed: a non-type parameter's value, which the read held as its stand-in";
    const std::string value = valued ? valueShape(read->second, held, &made->values) : std::string();
    if (!value.empty()) return "replayed: " + value;
    std::vector<PendingBody> closures;
    const std::string locals = localClassesMade(read->second, body.which, readFrames_[readOf(body)], &s, &closures);
    if (!locals.empty()) return "replayed: " + locals;
    for (const PendingBody &c : closures) {     // each lambda's call operator: a member of its closure, under this body's binding
        Bound inner;
        Substituted cs = s;
        cs.readShift = 0;
        const std::string why = memberShape(cls, c, cs, &inner);
        if (why.compare(0, 8, "covered:") != 0) return "replayed: a lambda whose call operator is " + why;
        bound_[p_.lookup_.functions_[c.which].symbol] = inner;
    }
    made->closures = closures;
    const std::vector<FrameEvent> &steps = readFrames_[readOf(body)];
    // A class the read named over the parameter is made at first need, as the function door's (m8r5e9).
    Needing needing = { &s, std::vector<std::pair<const Type *, const Type *> >() };
    Needing *const outerNeeding = needing_;
    needing_ = &needing;
    for (std::size_t k = 0; k < steps.size(); k++)     // a by-value local's class made where it is declared (m8r5e49: `lock_guard<mutex> h`)
        if (steps[k].kind == 'd' && overRead(s, steps[k].type) && !(steps[k].type->unqualified()->isPointer() || steps[k].type->isReference()) &&
            !need(s, steps[k].type).carried())
            return needing_ = outerNeeding, "replayed: a local of a class the read named over its parameter";
    needing_ = outerNeeding;
    made->read = read->second;
    made->s = s;
    std::vector<syntax::NodeId> requests;
    readReturns_ = p_.lookup_.functions_[body.which].returns;
    bodyReturns_ = readReturns_ != nullptr ? substitute(s, readReturns_).type : nullptr;
    bodyThis_ = p_.lookup_.functions_[body.which].isStaticMember ? -1 : p_.lookup_.functions_[body.which].constThis ? 1 : 0;
    struct CopiesBack { Copies *&at, *was; ~CopiesBack() { at = was; } } copiesBack = { copiesHeld_, copiesHeld_ };
    copiesHeld_ = &made->copies;
    std::vector<std::uint32_t> casts, *const outerCasts = castsHeld_;
    castsHeld_ = &casts;
    std::vector<Passed> passes, *const outerPassed = passedHeld_;
    passedHeld_ = &passes;
    std::map<std::uint32_t, std::pair<std::string, const Type *> > *const outerReturns = returnsHeld_;
    const std::vector<FrameEvent> *const outerFrames = returnFrames_;
    returnsHeld_ = &made->returns, returnFrames_ = &steps;
    needing_ = &needing;
    std::map<std::uint32_t, std::pair<std::size_t, const Type *> > *const outerReturned = returnsConverted_;
    std::map<std::uint32_t, std::pair<std::size_t, const Type *> > *const outerArrows = arrowsHeld_;
    std::map<std::uint32_t, std::pair<long long, const Type *> > *const outerEnumerators = enumeratorsHeld_;
    std::map<std::uint32_t, const Type *> *const outerPlains = plainsHeld_;
    returnsConverted_ = &made->converts, arrowsHeld_ = &made->arrows, enumeratorsHeld_ = &made->enumerators, plainsHeld_ = &made->plains;
    std::vector<std::pair<std::string, std::size_t> > shaped, *const usesOuter = p_.usesSeen_;
    p_.usesSeen_ = &shaped;
    const std::string shape = substShape(read->second, s, &made->calls, &made->members, &made->assigns, &requests, &made->deletes, &made->addresses);
    p_.usesSeen_ = usesOuter;
    if (usesOuter != nullptr) usesOuter->insert(usesOuter->end(), shaped.begin(), shaped.end());
    for (const std::pair<std::string, std::size_t> &u : shaped) made->shapeUses.push_back(u.second);
    castsHeld_ = outerCasts, passedHeld_ = outerPassed, returnsHeld_ = outerReturns, returnFrames_ = outerFrames, needing_ = outerNeeding,
    returnsConverted_ = outerReturned;
    arrowsHeld_ = outerArrows, enumeratorsHeld_ = outerEnumerators, plainsHeld_ = outerPlains;
    if (!shape.empty()) return "replayed: " + shape;
    const std::string ranged = rangesMade(read->second, s, made);
    if (!ranged.empty()) return "replayed: " + ranged;
    const auto unmade = [&](const Type *t) -> bool {     // a class the read named over the parameter the walk did not make
        bool held = !overRead(s, t);
        while (!held && (t->unqualified() != t || t->isPointer() || t->isReference() || t->isArray()))
            t = t->unqualified() != t ? t->unqualified() : t->isReference() ? t->referent() : t->pointee();
        for (std::size_t k = 0; !held && k < needing.made.size(); k++) held = t == needing.made[k].first;
        return !held;
    };
    for (std::size_t k = 0; k < steps.size(); k++)
        if (steps[k].kind == 'd' && unmade(steps[k].type)) return "replayed: a local of a class the read named over its parameter";
    for (std::vector<syntax::NodeId> work(1, read->second); !work.empty(); ) {
        const syntax::NodeId id = work.back();
        work.pop_back();
        for (std::uint32_t c = 0; c < p_.syntaxTree_.node(id).count; c++) work.push_back(p_.syntaxTree_.child(id, c));
        const std::unordered_map<std::uint32_t, Parser::Resolved>::const_iterator r = p_.resolutions_.find(id.v);
        if (r != p_.resolutions_.end() && (unmade(r->second.owner) || unmade(r->second.type)))
            return "replayed: a member of a class the read named over its parameter, which the walk did not make";
    }
    if (!made->returns.empty())     // m8r5f5: Box<int>::self/from - the read lays a local for the copy the replay builds in place
        return "replayed: a return by value of a class with a copy of its own, whose read lays a local the replay does not";
    // R5: the class's binding the outer layer, each call's deduction the inner, asked in the class's context as its replay asks.
    const Type *own = bodyOwner_ != nullptr ? bodyOwner_ : !s.to.empty() ? boundTo(s.to.back()) : nullptr;     // an ordinary class's: itself
    for (std::size_t q = 0; q < requests.size(); q++)
        if (ownMemberTemplates(requests[q]) == nullptr &&
            (own == nullptr || !own->isStructOrUnion() || classDeclares(own, p_.syntaxTree_.text(p_.syntaxTree_.child(requests[q], 0)))))
            return "replayed: a function template's call its class's member of the name may hide";
    plainsHeld_ = &made->plains;
    const std::string asked = requestAll(cls, &requests, s, &made->calls, &needing, &made->members);
    plainsHeld_ = outerPlains;
    if (!asked.empty()) return "replayed: under the class's binding, " + asked;
    // A noexcept member's requested call that may throw: the replay's [except.spec]/9 wrap, which madeWithoutReplay lays (Itanium).
    for (std::size_t q = 0; q < requests.size() && p_.lookup_.functions_[body.which].isNoexcept; q++)
        if (made->calls.count(requests[q].v) != 0 && !p_.lookup_.functions_[made->calls.at(requests[q].v)].isNoexcept)
            made->throws = !p_.target_.microsoftNames();
    returnsConverted_ = &made->converts;
    const std::string placed = placedAfter(s, made->calls, &made->deletes);
    returnsConverted_ = outerReturned;
    if (!placed.empty()) return "replayed: " + placed;
    needing_ = &needing, returnsConverted_ = &made->converts, enumeratorsHeld_ = &made->enumerators, plainsHeld_ = &made->plains;
    const std::string cast = castsAfter(s, &made->calls, &made->members, casts);
    needing_ = outerNeeding, returnsConverted_ = outerReturned, enumeratorsHeld_ = outerEnumerators, plainsHeld_ = outerPlains;
    if (!cast.empty()) return "replayed: " + cast;
    const std::string results = resultsTaken(read->second, requests, *made, s);
    if (!results.empty()) return "replayed: " + results;
    const std::string pass = passedAfter(made->calls, passes);
    if (!pass.empty()) return "replayed: " + pass;
    const std::string through = pointerCallsBind(read->second, s, made->calls);
    if (!through.empty()) return "replayed: " + through;
    const std::string inPlace = inPlaceReturns(read->second, s, made);     // after castsAfter: a held call's choice made
    if (!inPlace.empty()) return "replayed: " + inPlace;
    made->s.needed.insert(made->s.needed.end(), needing.made.begin(), needing.made.end());     // the made classes the body is typed and checked by, as the function door's
    for (const std::pair<const std::uint32_t, Type::StaticMember> &m : made->statics)     // [temp.inst]/3: defined where it is named
        if (!m.second.folded) p_.usedStaticMembers_.insert(m.second.symbol);
    return "covered: typed under the class's binding beside the replay";
}

// m8r5k46: `return substr(pos, npos);` - a return of a class with a copy of its own the read left unrecorded (Lowering::returnCopied):
// a call made to give the class by value builds it in the caller's object (buildReturned's form 2, Typer::returnBuilt), else it replays.
std::string Templates::inPlaceReturns(syntax::NodeId body, const Substituted &s, Bound *made) const {
    const syntax::Tree &st = p_.syntaxTree_;
    const Type *rt = bodyReturns_;
    if (rt == nullptr || rt->isReference() || !rt->unqualified()->isStructOrUnion() || !rt->unqualified()->isComplete() ||
        !rt->unqualified()->nonTrivialCopy())
        return std::string();
    for (std::vector<syntax::NodeId> work(1, body); !work.empty(); ) {
        const syntax::NodeId id = work.back();
        work.pop_back();
        for (std::uint32_t c = 0; c < st.node(id).count; c++) work.push_back(st.child(id, c));
        if (st.node(id).kind != syntax::Kind::Return) continue;
        const std::unordered_map<std::uint32_t, Parser::ReturnBuilt>::const_iterator b = p_.returnBuilt_.find(id.v);
        if ((b != p_.returnBuilt_.end() && b->second.form != 0) || made->returns.count(id.v) != 0) continue;
        syntax::NodeId o = st.node(id).count == 1 ? st.child(id, 0) : syntax::NodeId();
        while (o.valid() && st.node(o).kind == syntax::Kind::Paren && st.node(o).count == 1) o = st.child(o, 0);
        bool temporary = false;
        const Type *t = o.valid() && st.node(o).kind == syntax::Kind::Call ? resultClass(o, o, s, made->calls, made->members, &temporary) : nullptr;
        if (t == nullptr || !temporary || t->unqualified() != rt->unqualified())
            return "a return of a class with a copy of its own the read recorded no form for, not by a call giving it";
        made->inPlace.insert(id.v);
    }
    return std::string();
}

// m8r5k48: an in-place return's `T(...)` is the caller's object (form 3): layFrame lays it no pad, as the replay's.
bool Templates::inPlaceCallee(const Bound *b, std::uint32_t callee) const {
    const syntax::Tree &st = p_.syntaxTree_;
    for (const std::uint32_t q : b != nullptr ? b->inPlace : std::set<std::uint32_t>()) {
        syntax::NodeId o = st.node(syntax::NodeId(q)).count == 1 ? st.child(syntax::NodeId(q), 0) : syntax::NodeId();
        while (o.valid() && st.node(o).kind == syntax::Kind::Paren && st.node(o).count == 1) o = st.child(o, 0);
        if (o.valid() && st.node(o).kind == syntax::Kind::Call && st.node(o).count != 0 && st.child(o, 0).v == callee) return true;
    }
    return false;
}

// m8r5e14: a static data member a held body names, as the class `s` makes of its owner declares it, found by the read's name for it.
std::string Templates::staticUnder(const Substituted &s, const Type *read, const std::string &symbol, bool folded, bool tls, syntax::NodeId id,
                                   Bound *made) {
    const Type *owner = read != nullptr ? read->unqualified() : nullptr;
    if (owner == nullptr || !owner->isStructOrUnion()) return "a static member of no class recorded";
    if (tls) return "a static member of its own class, thread_local";
    const Type::StaticMember *mine = nullptr;
    for (const Type::StaticMember &m : owner->staticMembers()) if (m.symbol == symbol) mine = &m;
    if (mine == nullptr) return "a static member of its own class, declared in a base";
    const Type *to = substitute(s, owner).type;
    to = to != nullptr ? to->unqualified() : nullptr;
    const Type::StaticMember *theirs = to != nullptr && to->isStructOrUnion() ? to->findStaticMember(mine->name) : nullptr;
    if (theirs == nullptr || (to == owner && overRead(s, owner))) return "a static member of a class the binding does not make";
    if (theirs->folded != folded || theirs->isThreadLocal || theirs->type != substitute(s, mine->type).type)
        return "a static member of its own class, folded or typed apart from the read's";
    made->statics[id.v] = *theirs;
    return std::string();
}

// The read class standing for `made`, last in `s` (offsetUnder); before it the class the program declared under the read's own tag
// (`inner<$T0>`, made inside `outer`'s read before `inner<int>`'s), which the read's records may name in its place - a partial's
// own key, never the primary's id over its parameters (`pair<$T0,$T1>` in `pair<const T1, T2>` is another class).
void Templates::readStands(std::size_t start, const Type *made, Substituted *s) const {
    const std::map<std::size_t, std::pair<std::string, std::vector<Signature> > >::const_iterator k = readMembers_.find(start);
    const std::map<std::size_t, std::string>::const_iterator own = readOwn_.find(start);
    const Type *apart = own == readOwn_.end() || own->second.empty() ? nullptr : p_.lookup_.findTypedef(own->second);
    if (apart != nullptr && apart != readClass_.at(start) && apart->isStructOrUnion()) s->from.push_back(apart), s->to.push_back(made);
    s->from.push_back(readClass_.at(start));
    s->to.push_back(made);
    for (const MemberRecord &r : orderOf(start)) {     // slice 3r: each named member enumeration the made class's (3R-k: its record's name)
        if (r.enumAt == static_cast<std::size_t>(-1) || !r.enumPlain || r.enumTag.empty()) continue;
        const Type *mine = nullptr;     // the read's, by a data member of it or (3aa) a member function's return or parameter
        const std::string end = "::" + r.enumTag;
        std::vector<const Type *> carried;
        for (const Member &m : readClass_.at(start)->members()) carried.push_back(m.type);
        for (std::size_t f = 0; k != readMembers_.end() && f < k->second.second.size(); f++) {
            carried.push_back(k->second.second[f].returns);
            carried.insert(carried.end(), k->second.second[f].params.begin(), k->second.second[f].params.end());
        }
        for (const Type *c : carried) {
            const Type *u = c == nullptr ? nullptr : c->unqualified();
            if (u == nullptr) continue;
            if (u->isEnumeration() && u->tag().size() > end.size() &&
                u->tag().compare(u->tag().size() - end.size(), end.size(), end) == 0) mine = u;
        }
        const Type *theirs = made == nullptr || mine == nullptr ? nullptr : p_.lookup_.findTypedef(p_.tagKey("enum", made->tag() + "::" + r.enumTag));
        if (mine != nullptr && (made == nullptr || theirs != nullptr)) s->from.push_back(mine), s->to.push_back(theirs);
    }
}

// A specialization or a class nested in one the map does not carry (`Tree<$T0>::It`; `inner<int>` read inside `outer`'s read).
bool Templates::overRead(const Substituted &s, const Type *t) const {
    while (t != nullptr && (t->unqualified() != t || t->isPointer() || t->isReference() || t->isArray()))
        t = t->unqualified() != t ? t->unqualified() : t->isReference() ? t->referent() : t->pointee();
    return t != nullptr && t->isStructOrUnion() && substitute(s, t).type == t && t->tag().find('<') != std::string::npos;
}

const std::string &Templates::symbolUnder(const std::string &symbol) const {
    const std::map<std::string, std::string>::const_iterator m = readSymbol_.find(symbol);
    return m == readSymbol_.end() ? symbol : m->second;
}

// A data member of the read class, named `m`, `.m` or `->m`, at its offset in the class `s` puts in its place; else `offset`.
// Named alone, its record has no owner: its own class, the read class last in a covered class's map.
int Templates::offsetUnder(const Substituted &s, const Type *owner, const std::string &spelled, int offset) const {
    if (owner == nullptr && !s.from.empty() && s.from.back()->isStructOrUnion()) owner = s.from.back();
    const Type *to = owner != nullptr ? substitute(s, owner->unqualified()).type->unqualified() : nullptr;
    const std::string name = spelled.substr(spelled.compare(0, 2, "->") == 0 ? 2 : spelled.compare(0, 1, ".") == 0 ? 1 : 0);
    if (to == nullptr || to == owner->unqualified() || !to->isStructOrUnion() || to->findMember(name) == nullptr) return offset;
    return to->findMember(name)->offset;
}

// A read member's array of no bound (`bytes[sizeof(T)]`) as the bound the program's class lays it with; else `t` as it is.
const Type *Templates::boundUnder(const Substituted &s, const Type *owner, const std::string &spelled, const Type *t) const {
    if (t == nullptr || !t->isArray() || t->length() != -1) return t;
    if (owner == nullptr && !s.from.empty() && s.from.back()->isStructOrUnion()) owner = s.from.back();
    const Type *to = owner != nullptr ? substitute(s, owner->unqualified()).type->unqualified() : nullptr;
    const std::string name = spelled.substr(spelled.compare(0, 2, "->") == 0 ? 2 : spelled.compare(0, 1, ".") == 0 ? 1 : 0);
    const Member *m = to != nullptr && to->isStructOrUnion() ? to->findMember(name) : nullptr;
    return m != nullptr && m->type->isArray() && m->type->length() > 0 ? p_.types_.arrayOf(t->pointee(), m->type->length()) : t;
}

void Templates::noteMade(const std::string &key, std::size_t from, std::size_t fnFrom) {
    if (!making_) return;
    const std::size_t fnTo = p_.lookup_.functions_.size();
    seatLog_.push_back(Seat{ specializations_.size() - 1, std::string(), fnFrom > fnTo ? fnTo : fnFrom, fnTo });
    seat_[key].assign(seatLog_.begin() + static_cast<long>(from), seatLog_.end());
}

// The program's ask for what a held class's making made: seated last, as its replay would have made it there.
void Templates::asked(const std::string &key, std::size_t pos) {
    if (p_.patternUses_) return;
    const std::map<std::string, std::vector<Seat> >::iterator seated = seat_.find(key);
    if (seated == seat_.end()) return;
    if (making_) { seatLog_.push_back(Seat{ 0, key, 0, 0 }); return; }
    const std::size_t at = p_.lookup_.functions_.size();
    std::vector<Seat> log;
    log.swap(seated->second);
    seat_.erase(seated);
    for (std::size_t i = 0; i < log.size(); i++) {
        if (!log[i].key.empty()) { asked(log[i].key, pos); continue; }
        for (std::size_t f = log[i].fnFrom; f < log[i].fnTo; f++) fnSeat_.insert(std::make_pair(f, at));
        if (specializations_[log[i].index].emitted) continue;
        Specialization sp = specializations_[log[i].index];
        specializations_[log[i].index].emitted = true;
        specializations_[log[i].index].name.clear();
        specializations_[log[i].index].key.clear();
        specializations_[log[i].index].bodies.clear();
        seat_.erase(sp.key);
        sp.pos = pos;
        sp.depth = p_.instantiationDepth_ + 1;
        specializations_.push_back(sp);
        reseated_++;
    }
}

// Each class the read just ended needed the members of, made here; true if one was completed, and the read is worth making again.
bool Templates::makeWanted() {
    std::vector<const Type *> want;
    want.swap(wanted_);
    // Inside a class still being defined the class may name it, incomplete: left held, refused by name as before.
    if (!p_.classStack_.empty() || p_.currentClass_ != nullptr) want.clear();
    bool made = false;
    const bool was = making_;
    for (std::size_t i = 0; i < want.size(); i++) {
        const std::map<const Type *, Held>::iterator h = held_.find(want[i]);
        if (h == held_.end() || want[i]->isComplete()) continue;
        const Held it = h->second;
        held_.erase(h);
        const std::string tag = specializationKey(it.decl.name, it.args);
        if (p_.lookup_.findTypedef(tag) != nullptr) continue;
        making_ = true;
        makeClass(it.decl, tag, it.binding, it.values, it.args, it.packs, it.pos);
        making_ = was;
        made = made || want[i]->isComplete();
    }
    held_.clear();
    if (!making_) seatLog_.clear();
    return made;
}

// One member template's body replayed as the specialization `display` of `key`, its parameters already bound.
void Templates::replayMemberTemplate(const TemplateDecl &mt, const std::string &display, const std::string &key,
                                     const std::vector<TemplateArg> &args, const Type *patternFn, bool declOnly) {
    const bool wasInst = p_.memberTemplateInst_;
    const std::string wasOf = p_.memberTemplateOf_;
    const std::string wasName = p_.memberTemplateName_;
    const std::vector<TemplateArg> wasArgs = p_.memberTemplateArgs_;
    const Type *wasPattern = p_.memberTemplatePattern_;
    p_.memberTemplateInst_ = true;
    p_.memberTemplateOf_ = mt.name;
    p_.memberTemplateName_ = display;
    p_.memberTemplateArgs_ = args;
    p_.memberTemplateAccess_ = mt.memberAccess;
    p_.memberTemplatePattern_ = patternFn;

    std::vector<Parser::PendingBody> one(1);
    one[0].tag = mt.ownerTag;
    one[0].start = mt.afterParams;
    one[0].local = mt.ownerLocal.empty() ? mt.ownerTag : mt.ownerLocal;
    one[0].key = key;
    one[0].which = memberTemplateWhich_;
    if (mt.isConstructor && one[0].which != Parser::PendingBody::npos()) one[0].key = Parser::constructorKey(mt.ownerTag);     // memberNamed's C2
    memberTemplateWhich_ = Parser::PendingBody::npos();
    // Defined at namespace scope: replayed as written there, `C::f` read in the namespace it was written in.
    if (mt.outOfLineBody) { one[0].freeFunction = true; one[0].tag.clear(); }
    struct Restore {
        Parser *p; bool inst; std::string of, name; std::vector<TemplateArg> args; const Type *pattern;
        bool statik, declOnly; std::vector<std::string> ns;
        ~Restore() {
            p->memberTemplateInst_ = inst; p->memberTemplateOf_ = of; p->memberTemplateName_ = name;
            p->memberTemplateArgs_ = args; p->memberTemplatePattern_ = pattern;
            p->memberTemplateStatic_ = statik; p->memberTemplateDeclOnly_ = declOnly; p->namespaceStack_ = ns;
        }
    } restore{ &p_, wasInst, wasOf, wasName, wasArgs, wasPattern, p_.memberTemplateStatic_,
               p_.memberTemplateDeclOnly_, p_.namespaceStack_ };
    p_.memberTemplateStatic_ = mt.staticMember;
    p_.memberTemplateDeclOnly_ = declOnly;
    p_.namespaceStack_ = p_.namespacePathStack(mt.ns);
    p_.replayInlineBodies(one);
}

// The specialization these arguments ask for, made if it is new.
const Parser::Signature *Templates::instantiateMemberTemplate(
    const TemplateDecl &mt, const std::vector<const Type *> &binding,
    const std::vector<long long> &values,
    const std::vector<TemplateArg> &args, std::size_t pos) {
    const DoorAt memberTemplateDoor(this, "member template");
    // head<3>; a constructor's is spelled from the class's name, CMatrix<3>, and keyed apart from it.
    const std::string display =
        specializationKey(mt.isConstructor ? mt.ownerLocal : mt.name, args);
    const std::string key = mt.ownerTag + "::" + display;
    // Two templates of one name may each be instantiated at K = 3: the cache is per template.
    const std::string made = key + "@" + std::to_string(mt.declaredAt != 0 ? mt.declaredAt : mt.afterParams);
    if (memberTemplateMade_.count(made) != 0) return &p_.lookup_.functions_[memberTemplateMade_[made]];
    const std::size_t before = p_.lookup_.functions_.size();
    const Parser::ReplayUses replayed(&p_);
    for (std::size_t i = 0; i < binding.size(); i++)     // over a pattern's parameter, it is the pattern's still
        if (binding[i] != nullptr && p_.dependentType(binding[i])) p_.patternUses_ = replayed.was;
    // Its body is replayed into the unit at once, which no layer takes back.
    if (replayed.was && !p_.patternUses_) throw SubstitutionFailure("a member template specialization the program has not asked for yet");
    if (!mt.defined && mt.declaredAt == 0)
        p_.src_.fail(pos, "'" + mt.ownerTag + "::" + mt.name + "' is declared but "
                       "not defined, so there is nothing to instantiate");
    // [temp.point]: a call before the definition declares the specialization; the definition replays its body.
    const bool declOnly = !mt.defined;
    // R5: one asked for directly, declared from its signature substituted (as a formed trial's) and made from the read where it can be.
    Packs own(mt.params.size());
    for (std::size_t i = 0; i < args.size() && i < own.size(); i++)
        if (args[i].isPack) { own[i] = args[i].pack; own[i].values = args[i].packValues; }
    const Type *formed = memberTemplateWhich_ == Parser::PendingBody::npos() && memberTemplateWhy_.empty() && !declOnly
                         ? formedMember(mt, binding, values, own) : nullptr;
    const Signature *declared = formed != nullptr ? declareFormedMember(mt, Owed{ binding, values, args, pos }, formed, false) : nullptr;
    if (declared != nullptr)
        memberTemplateWhy_ = madeMemberTemplate(mt, Owed{ binding, values, args, pos }, static_cast<std::size_t>(declared - &p_.lookup_.functions_[0]));
    if (declOnly)
        owedBodies_[mt.ownerTag + "::" + mt.name + "@" + std::to_string(mt.declaredAt)].push_back(
            Owed{ binding, values, args, pos });

    Parser::BoundParams bound(&p_);
    std::vector<Shadow> &undo = bound.undo;
    // The class's parameters first (N), then the member's own (M) - two layers,
    // the whole reason a member template records the class's binding.
    if (!mt.classParams.empty())
        bindTemplateParameters(mt.classParams, mt.classBinding, mt.classValues, mt.classPacks, &undo);
    // A member template's own pack is carried in its argument list.
    Packs packs(mt.params.size());
    for (std::size_t i = 0; i < args.size() && i < packs.size(); i++)
        if (args[i].isPack) { packs[i] = args[i].pack; packs[i].values = args[i].packValues; }
    bindTemplateParameters(mt.params, binding, values, packs, &undo);

    // **The pattern the Itanium name is spelled from** is the declaration's read (ParserType's, or the
    // out-of-line definition's): the member's own parameters as themselves, the class's bound - not read again.
    const Type *patternFn = mt.pattern;
    if (patternFn == nullptr) p_.src_.fail(pos, "'" + mt.ownerTag + "::" + mt.name + "' has no pattern signature kept at its declaration");

    bool ownPack = false;
    for (std::size_t i = 0; i < mt.params.size(); i++) ownPack = ownPack || mt.params[i].isPack;
    const bool making = memberTemplateWhich_ != Parser::PendingBody::npos() && memberMade_.count(mt.afterParams) != 0;     // madeMember's
    if (!declOnly && !memberTemplateWhy_.empty()) countWhy(MemberTemplate, memberTemplateWhy_);
    else if (!declOnly && !making)     // a declaration alone owes its body, counted where the definition replays it
        countWhy(MemberTemplate, mt.isConstructor ? "a constructor" : ownPack ? "an own pack"
                                 : memberTemplateRead_.count(mt.afterParams) == 0 ? "a body the read did not read"
                                 : mt.classParams.empty() ? "one layer, a body read" : "two layers, a body read");
    memberTemplateWhy_.clear();
    const std::size_t bodiesFrom = p_.syntaxTree_.size();
    replayMemberTemplate(mt, display, key, args, patternFn, declOnly);
    holdBodies(bodiesFrom);
    bound.unbindNow();

    // The function this replay declared under the key - the first one past `before`.
    const std::vector<std::size_t> *had = p_.lookup_.overloadsOf(key);
    if (had == nullptr) return nullptr;
    for (std::size_t i = 0; i < had->size(); i++)
        if ((*had)[i] >= before) {
            memberTemplateMade_[made] = (*had)[i];
            if (mt.isExplicit) p_.lookup_.functions_[(*had)[i]].isExplicit = true;
            return &p_.lookup_.functions_[(*had)[i]];
        }
    return &p_.lookup_.functions_[(*had)[0]];
}

// The specializations a call declared before this definition: each body replayed now, under the name it has.
void Templates::definedOutOfLine(const TemplateDecl &mt) {
    if (mt.classParams.empty() && mt.classBinding.empty()) readDeclaration(mt, ReadMember);     // an ordinary class's, read where it is defined
    const std::map<std::string, std::vector<Owed> >::iterator o =
        owedBodies_.find(mt.ownerTag + "::" + mt.name + "@" + std::to_string(mt.declaredAt));
    if (o == owedBodies_.end()) return;
    const std::vector<Owed> owed = o->second;
    owedBodies_.erase(o);
    const std::size_t resume = p_.at_;
    for (const Owed &w : owed) {
        const std::string made = mt.ownerTag + "::" +
            specializationKey(mt.isConstructor ? mt.ownerLocal : mt.name, w.args) + "@" + std::to_string(mt.declaredAt);
        const std::map<std::string, std::size_t>::iterator had = memberTemplateMade_.find(made);
        const bool cached = had != memberTemplateMade_.end();
        const std::size_t was = cached ? had->second : 0;
        if (cached) memberTemplateMade_.erase(had);
        instantiateMemberTemplate(mt, w.binding, w.values, w.args, w.pos);
        if (cached) memberTemplateMade_[made] = was;
    }
    p_.at_ = resume;
}

// R5 step 3: a formed trial's specialization declared from its substituted signature, as the replay would register it
// (ParserTopLevel's branch); its body is owed until it is chosen. Null where another of these parameters is the replay's.
const Signature *Templates::declareFormedMember(const TemplateDecl &mt, const Owed &w, const Type *formed, bool owe) {
    const std::string display = specializationKey(mt.isConstructor ? mt.ownerLocal : mt.name, w.args);     // instantiateMemberTemplate's
    const std::string key = mt.ownerTag + "::" + display;
    const std::string made = key + "@" + std::to_string(mt.declaredAt != 0 ? mt.declaredAt : mt.afterParams);
    if (memberTemplateMade_.count(made) != 0) return &p_.lookup_.functions_[memberTemplateMade_[made]];
    const Type *owner = p_.lookup_.findTypedef(mt.ownerTag);
    if (owner == nullptr || !owner->isStructOrUnion()) return nullptr;
    if (const std::vector<std::size_t> *set = p_.lookup_.overloadsOf(key))
        for (std::size_t k = 0; k < set->size(); k++) {
            const Signature &d = p_.lookup_.functions_[(*set)[k]];
            if (!d.fromTemplate) continue;
            if (owe || d.defined || d.params != formed->params() || d.returns != formed->returns()) return nullptr;
            memberTemplateMade_[made] = (*set)[k];     // a call before the definition declared it (definedOutOfLine's owed)
            return &d;
        }
    struct Back {
        Parser *p; std::string name; std::vector<TemplateArg> args; Access access; const Type *pattern; std::vector<std::size_t> defaults;
        ~Back() { p->memberTemplateName_ = name; p->memberTemplateArgs_ = args; p->memberTemplateAccess_ = access;
                  p->memberTemplatePattern_ = pattern; p->pendingDefaults_ = defaults; }
    } back{ &p_, p_.memberTemplateName_, p_.memberTemplateArgs_, p_.memberTemplateAccess_, p_.memberTemplatePattern_, p_.pendingDefaults_ };
    p_.memberTemplateName_ = display;
    p_.memberTemplateArgs_ = w.args;
    p_.memberTemplateAccess_ = mt.memberAccess;
    p_.memberTemplatePattern_ = mt.pattern;
    p_.pendingDefaults_.clear();
    const std::size_t at = p_.lookup_.functions_.size();
    p_.declareMemberSpecialization(mt.ownerTag, owner, mt.name, formed->returns(), formed->params(), formed->isVariadicFn(),
                                   mt.patternConst, mt.patternRef, mt.staticMember, w.pos);
    memberTemplateMade_[made] = at;
    if (mt.isExplicit) p_.lookup_.functions_[at].isExplicit = true;     // as instantiateMemberTemplate marks it
    if (!owe) return &p_.lookup_.functions_[at];
    owedFormed_.push_back(OwedFormed());     // built member by member: the self-host lowers no aggregate of these
    owedFormed_.back().mt = mt;
    owedFormed_.back().w = w;
    owedFormed_.back().at = at;
    owedFormed_.back().made = made;
    return &p_.lookup_.functions_[at];
}

namespace {
// A failure inside it is an answer and prints nothing (Source's trial alone: no token is read again, so nothing to put back).
struct Diagnosed {
    explicit Diagnosed(const Source *s) : s_(s) { s_->beginTrial(); }
    ~Diagnosed() { s_->endTrial(); }
    const Source *s_;
};
}

// R5: a member template's signature under its class's binding and its own, as a formed trial substitutes it; null where it
// holds what the substitution does not carry, or the made path does not take it (madeMemberTemplate's limits).
const Type *Templates::formedMember(const TemplateDecl &mt, const std::vector<const Type *> &binding, const std::vector<long long> &values, const Packs &packs) {
    if (!substitute_ || checkBodies_ || p_.patternUses_ || !mt.patternPlain || mt.layered || mt.pattern == nullptr) return nullptr;
    const std::size_t pack = ownPack(mt);
    for (std::size_t i = 0; i < mt.params.size(); i++) {
        if (i == pack && pack < packs.size() && readBody_.count(arityKey(mt.afterParams, packs[pack].size())) != 0) {
            for (std::size_t m = 0; m < packs[pack].size(); m++)
                if (packs[pack][m] == nullptr || p_.dependentType(packs[pack][m])) return nullptr;
            continue;
        }
        if (mt.params[i].isPack || i >= binding.size() || binding[i] == nullptr || p_.dependentType(binding[i])) return nullptr;
    }
    for (std::size_t k = 0; k < mt.classBinding.size(); k++) {
        const bool pack = k < mt.classParams.size() && mt.classParams[k].isPack && k < mt.classPacks.size();
        for (std::size_t m = 0; pack && m < mt.classPacks[k].size(); m++)
            if (mt.classPacks[k][m] == nullptr || p_.dependentType(mt.classPacks[k][m])) return nullptr;
        if (pack ? mt.classBinding[k] != nullptr : mt.classBinding[k] == nullptr || p_.dependentType(mt.classBinding[k])) return nullptr;
    }
    Substituted s;
    if (trialSubstituted(mt, binding, values, pack < mt.params.size() ? packs : Packs(mt.params.size()), &s, true) != nullptr) return nullptr;
    const Substitution r = substitute(s, mt.pattern, Declared);
    return r.carried() && formedWhy(mt, r.type) == nullptr ? r.type : nullptr;
}

// R5: a formed specialization's body typed as the member door types a member's (memberShape) under its class's binding and its
// own, the own parameters the read's past the class's; covered, madeMember makes it where its replay would stand. Else why not.
std::string Templates::madeMemberTemplate(const TemplateDecl &mt, const Owed &w, std::size_t at) {
    if (!substitute_ || checkBodies_) return std::string();
    const std::map<std::string, Substituted>::const_iterator c = coveredClass_.find(mt.ownerTag);
    const bool plain = mt.classParams.empty() && mt.classBinding.empty();     // an ordinary class's member template: no class binding
    if (c == coveredClass_.end() && !plain) return "replayed: its class replayed";
    std::size_t cls = 0;
    while (cls < specializations_.size() && !(specializations_[cls].isClass && specializations_[cls].key == mt.ownerTag)) cls++;
    if (cls == specializations_.size() && !plain) return "replayed: no specialization of its class";
    const std::size_t pack = ownPack(mt);
    std::size_t length = 0;
    for (std::size_t i = 0; i < mt.params.size(); i++)
        if (mt.params[i].isPack && (i != pack || i >= w.args.size() || !w.args[i].isPack)) return "replayed: an own pack";
        else if (mt.params[i].isPack) length = w.args[i].pack.size();
    const std::size_t readKey = pack < mt.params.size() ? arityKey(mt.afterParams, length) : mt.afterParams;
    if (readKey != mt.afterParams && readBody_.count(readKey) == 0) return "replayed: an own pack, no body read for its length";
    Specialization owner;
    owner.key = mt.ownerTag, owner.isClass = true;
    if (cls < specializations_.size()) owner = specializations_[cls];
    Substituted s = c != coveredClass_.end() ? c->second : Substituted();
    if (s.values.size() > mt.classParams.size()) return "replayed: class values past its parameters";
    s.values.resize(mt.classParams.size() + w.values.size(), 0);
    if (s.packs.size() > mt.classParams.size()) return "replayed: class packs past its parameters";
    s.packs.resize(mt.classParams.size() + mt.params.size());
    if (readKey != mt.afterParams && s.readShift != 0) return "replayed: an own pack in a class read for its own pack's length";
    if (readKey != mt.afterParams) s.readShift = readKey - mt.afterParams;
    for (std::size_t i = 0; i < mt.params.size(); i++) {
        const std::size_t end = !s.from.empty() && s.from.back()->isStructOrUnion() ? s.from.size() - 1 : s.from.size();     // madeIn's last
        if (i == pack) {
            for (std::size_t m = 0; m < length; m++) {
                if (w.args[i].pack[m] == nullptr || p_.dependentType(w.args[i].pack[m])) return "replayed: an own parameter unbound";
                s.from.insert(s.from.begin() + static_cast<std::ptrdiff_t>(end + m), p_.types_.packMember(static_cast<int>(mt.classParams.size() + i), m));
                s.to.insert(s.to.begin() + static_cast<std::ptrdiff_t>(end + m), w.args[i].pack[m]);
            }
            continue;
        }
        if (i >= w.binding.size() || w.binding[i] == nullptr || p_.dependentType(w.binding[i])) return "replayed: an own parameter unbound";
        s.from.insert(s.from.begin() + static_cast<std::ptrdiff_t>(end), p_.types_.templateParam(static_cast<int>(mt.classParams.size() + i)));
        s.to.insert(s.to.begin() + static_cast<std::ptrdiff_t>(end), w.binding[i]);
        if (i < w.values.size()) s.values[mt.classParams.size() + i] = w.values[i];
    }
    Parser::PendingBody body;
    body.tag = mt.ownerTag;
    body.start = mt.afterParams;
    body.local = mt.ownerLocal.empty() ? mt.ownerTag : mt.ownerLocal;
    body.key = mt.isConstructor ? Parser::constructorKey(mt.ownerTag) : mt.ownerTag + "::" + p_.lookup_.functions_[at].name;
    body.which = at;
    Bound made;
    const Type *wasOwner = bodyOwner_;
    bodyOwner_ = plain ? p_.lookup_.findTypedef(mt.ownerTag) : nullptr;
    ownParams_ = &mt.params;
    const std::string why = memberShape(owner, body, s, &made);
    ownParams_ = nullptr;
    bodyOwner_ = wasOwner;
    if (why.compare(0, 8, "covered:") != 0) return why;
    bound_[p_.lookup_.functions_[at].symbol] = made;
    memberMade_[body.start] = std::make_pair(p_.lookup_.functions_[at].symbol, made.s);
    memberTemplateWhich_ = at;
    return std::string();
}

// [temp.point]: a formed specialization's body, owed since its trial, replayed at the unit's end for each one chosen.
void Templates::replayOwedMembers() {
    std::vector<OwedFormed> owed;
    owed.swap(owedFormed_);
    for (const OwedFormed &o : owed) {
        if (o.at >= p_.lookup_.functions_.size() || !p_.lookup_.functions_[o.at].used) { owedFormed_.push_back(o); continue; }
        memberTemplateMade_.erase(o.made);     // the replay finds the declaration and defines it
        const std::vector<std::string> wasStack = p_.namespaceStack_;
        p_.namespaceStack_ = Parser::namespacePathStack(o.mt.ns);
        try {
            const Diagnosed quiet(&p_.src_);     // a body's error is thrown, and named below as the trial's replay names it
            memberTemplateWhy_ = madeMemberTemplate(o.mt, o.w, o.at);
            instantiateMemberTemplate(o.mt, o.w.binding, o.w.values, o.w.args, o.w.pos);
            memberMade_.erase(o.mt.afterParams);
            memberTemplateWhich_ = Parser::PendingBody::npos();
            memberTemplateWhy_.clear();
        } catch (const SubstitutionFailure &f) {
            p_.namespaceStack_ = wasStack;
            if (f.unsupported) p_.src_.fail(f.pos, f.why);
            p_.src_.fail(f.pos, f.why + " - in the instantiation of '" + o.made.substr(0, o.made.rfind('@')) +
                                "', asked for at " + p_.src_.where(o.w.pos));
        }
        p_.namespaceStack_ = wasStack;
        memberTemplateMade_[o.made] = o.at;
    }
}

// The enclosing namespaces, the using-directives' and the operands' associated ones (inline aliases too); a
// template declared in none of them is no candidate - `N::R`'s for an `N::S` (p150 dt15).
std::vector<TemplateDecl> Templates::operatorTemplates(const std::string &name,
                                                       const std::vector<const Type *> &operands) const {
    std::vector<TemplateDecl> got;
    const std::map<std::string, std::vector<TemplateDecl> >::const_iterator it = fnTemplates_.find(name);
    if (it == fnTemplates_.end()) return got;
    std::vector<std::string> reach = p_.lookup_.associatedPrefixes(operands, true);
    std::string enclosing;
    reach.push_back(enclosing);
    for (const std::string &n : p_.namespaceStack_) reach.push_back(enclosing += n + "::");
    for (const std::string &u : p_.lookup_.usingNamespaces_) reach.push_back(u + "::");
    auto reached = [&](const std::string &prefix) { return std::find(reach.begin(), reach.end(), prefix) != reach.end(); };
    for (const TemplateDecl &d : it->second) {
        bool in = reached(d.ns);
        for (const std::string &alt : p_.lookup_.inlineAliasPrefixes(d.ns)) in = in || reached(alt);
        if (in) got.push_back(d);
    }
    return got;
}

std::vector<TemplateDecl> Templates::templatesNamed(const std::string &name, const std::string &scope,
                                                         std::string *ns) const {
    const std::string::size_type cut = name.rfind("::");
    const std::string q = cut == std::string::npos ? std::string() : name.substr(0, cut + 2);
    const std::string bare = cut == std::string::npos ? name : name.substr(cut + 2);
    ns->clear();
    std::map<std::string, std::vector<TemplateDecl> >::const_iterator it = fnTemplates_.find(bare);
    if (it == fnTemplates_.end()) return std::vector<TemplateDecl>();
    std::string here = scope.empty() ? p_.namespacePrefix() : scope + "::";
    if (!scope.empty()) {
        std::vector<TemplateDecl> got;
        for (const TemplateDecl &d : it->second)
            if (d.ns == here) got.push_back(d);
        if (!got.empty()) *ns = here;
        return got.empty() ? it->second : got;
    }
    for (;;) {
        std::vector<TemplateDecl> got;
        for (const TemplateDecl &d : it->second)
            if (d.ns == here + q) got.push_back(d);
        if (!got.empty()) { *ns = here + q == "" ? "::" : here + q; return got; }
        if (here.empty()) break;
        const std::string::size_type up = here.rfind("::", here.size() - 3);
        here = up == std::string::npos ? std::string() : here.substr(0, up + 2);
    }
    return it->second;
}

// [basic.lookup.unqual]/1 for a call: an ordinary function in an enclosing namespace hides the templates of
// a namespace no enclosing one is - `copy(r)` in `mir` is `mir::copy`, not `std::copy` (M1, MirWebs.cpp).
bool Templates::functionHidesTemplates(const std::string &name) const {
    std::string ns;
    templatesNamed(name, std::string(), &ns);
    if (!ns.empty()) return false;
    const std::string key = p_.lookup_.qualifyForLookup(name, &sema::Lookup::hasFunctionNamed);
    if (key == name) return false;
    if (const std::vector<std::size_t> *set = p_.lookup_.overloadsOf(key))
        for (std::size_t i : *set)
            if (!p_.lookup_.functions_[i].fromTemplate) return true;
    return false;
}

// R5-d step 3: a trial a body's request ran is counted there; the same trial its replay runs after (beside it, or falling back
// past a later request) is the request's twin, not counted again.
bool Templates::trialAgain(std::size_t start, const std::vector<const Type *> &binding, const std::vector<long long> &values) {
    if (asked_ == nullptr) return false;
    int &n = (*asked_)[std::make_pair(std::make_pair(start, binding), values)];
    if (requesting_) {
        n++;
        return false;
    }
    if (n == 0) return false;
    n--;
    return true;
}

void Templates::instantiateViableTemplates(const std::vector<TemplateDecl> &overloads,
                                        const std::vector<const Type *> &argTypes, std::size_t pos,
                                        const std::vector<const Type *> *written, std::vector<std::string> *made) {
    for (std::size_t k = 0; k < overloads.size(); k++) {
        const TemplateDecl &decl = overloads[k];
        const DoorAt trialDoor(this, "SFINAE trial");
        std::vector<const Type *> binding;
        std::vector<long long> values;
        Packs packs;
        std::string why;
        const long defaultsBefore = deducedDefaults_;
        const std::size_t explicitCount = written != nullptr ? written->size() : 0;
        if (explicitCount > decl.params.size()) continue;
        if (written != nullptr) binding = *written, binding.resize(decl.params.size(), nullptr), values.assign(decl.params.size(), 0);
        if (!deduceTemplateArguments(decl, argTypes, &binding, &values, &packs,
                                     &why, explicitCount))
            continue;
        const std::vector<TemplateArg> args = argumentsFromBinding(decl.params, binding, values, packs);
        const std::string shape = trialShape(decl, deducedDefaults_ != defaultsBefore);
        // R5 step 1: a trial falls back where it re-reads; one its substitution decides with no re-read is made, as a body is.
        bool counted = trialAgain(decl.start, binding, values);
        const auto fellBack = [&]() { if (!counted) { countWhy(SfinaeTrial, "a function template, " + shape); counted = true; } };
        std::vector<std::string> folded;     // 4d: the trial still decides
        if (substitute_ && shape == "a value over the parameters") valueTrial(decl, binding, values, packs, pos, &folded);
        // 4e: a signature of types the kernel shows cannot be formed drops the candidate with no re-read; the check replays it beside.
        const Type *formed = nullptr;     // and one that forms is declared from its substituted signature, with no re-read
        std::string failed;
        try {
            bool declare = false;
            {
                // The kernel's ids made at the use inside the replay's trial: a class that cannot be made is a failure, its read put back.
                Parser::Trial trial(&p_);
                if (substitute_ && shape != "no pattern signature kept" && (shape != "a value over the parameters" || !folded.empty()))
                    failed = sfinaeSubstituted(decl, binding, values, packs, pos, &formed);
                if (!failed.empty() && !checkBodies_) { count(SfinaeFailed); continue; }
                declare = formed != nullptr && !checkBodies_;
                if (!declare) {
                    fellBack();
                    const Parser::Signature &read = p_.instantiate(decl, binding, values, args, pos, packs);
                    if (made != nullptr) made->push_back(read.symbol);
                    if (checkBodies_ && !folded.empty()) valueHeld(folded, true);
                    if (!failed.empty()) sfinaeReport_["held: differ: substituted a failure, the replay formed it"]++;
                    if (formed != nullptr) sfinaeReport_[formedHeld(decl, formed, read)]++;
                }
            }
            if (declare) {
                const Diagnosed quiet(&p_.src_);     // [temp.deduct]/8 still: a name the linker cannot hold drops the candidate
                const std::string symbol = p_.instantiate(decl, binding, values, args, pos, packs, formed).symbol;
                if (made != nullptr) made->push_back(symbol);
            }
        } catch (const SubstitutionFailure &f) {
            fellBack();
            if (checkBodies_ && !folded.empty()) valueHeld(folded, false);
            if (!failed.empty()) sfinaeReport_[f.why == failed ? "held: the replay's failure" : "held: both failed, in other words: " + f.why]++;
            if (formed != nullptr) sfinaeReport_["held: differ: substituted a formed signature, the replay failed: " + f.why]++;
            count(SfinaeFailed);
            // This template does not apply; the others still might - unless
            // what stopped it was a feature this compiler has not built, which
            // is not [temp.deduct]/8's business and must not be swallowed.
            if (f.unsupported) p_.src_.fail(f.pos, f.why);
        }
    }
}

// **A member function template as an overload-resolution candidate.**
void Templates::instantiateViableMemberTemplates(
    const Type *cls, const std::string &name,
    const std::vector<const Type *> &argTypes, std::size_t pos) {
    if (cls == nullptr || cls->tag().empty()) return;
    std::map<std::string, std::vector<TemplateDecl> >::const_iterator it =
        memberTemplates_.find(cls->tag() + "::" + name);
    if (it == memberTemplates_.end()) return;
    const std::vector<TemplateDecl> all = it->second;
    for (std::size_t t = 0; t < all.size(); t++) instantiateViableMemberTemplate(all[t], argTypes, pos);
}

void Templates::instantiateViableMemberTemplatesUnder(
    const std::string &key, const std::vector<const Type *> &argTypes, std::size_t pos) {
    std::map<std::string, std::vector<TemplateDecl> >::const_iterator it =
        memberTemplates_.find(key);
    if (it == memberTemplates_.end()) return;
    const std::vector<TemplateDecl> all = it->second;
    for (std::size_t t = 0; t < all.size(); t++) instantiateViableMemberTemplate(all[t], argTypes, pos);
}

void Templates::instantiateConstructorTemplates(const Type *cls,
                                             const std::vector<const Type *> &argTypes,
                                             std::size_t pos) {
    if (cls == nullptr || !cls->isStructOrUnion() || cls->tag().empty()) return;
    instantiateViableMemberTemplatesUnder(Parser::constructorKey(cls->unqualified()->tag()), argTypes, pos);
}

void Templates::instantiateConstructorTemplates(const Type *cls, const std::vector<ExprPtr> &args,
                                             std::size_t pos) {
    std::vector<const Type *> argTypes;
    for (std::size_t i = 0; i < args.size(); i++) argTypes.push_back(deductionArgType(*args[i]));
    instantiateConstructorTemplates(cls, argTypes, pos);
}

// A member template's arguments deduced under its class's binding, opened for the deduction alone.
bool Templates::deducesUnderClass(const TemplateDecl &mt, const std::vector<const Type *> &argTypes, std::vector<const Type *> *binding,
                                  std::vector<long long> *values, Packs *packs, std::string *why) {
    Parser::BoundParams bound(&p_);
    if (!mt.classParams.empty())
        bindTemplateParameters(mt.classParams, mt.classBinding, mt.classValues, mt.classPacks, &bound.undo);
    return deduceTemplateArguments(mt, argTypes, binding, values, packs, why);
}

// One member template as a candidate: deduced, and instantiated where that works.
void Templates::instantiateViableMemberTemplate(const TemplateDecl &mt,
                                             const std::vector<const Type *> &argTypes,
                                             std::size_t pos) {

    std::vector<const Type *> binding;
    std::vector<long long> values;
    Packs packs;
    std::string why;
    const DoorAt trialDoor(this, "SFINAE trial");
    const long defaultsBefore = deducedDefaults_;
    if (!deducesUnderClass(mt, argTypes, &binding, &values, &packs, &why)) return;
    const bool defaulted = deducedDefaults_ != defaultsBefore;

    const std::vector<TemplateArg> args = argumentsFromBinding(mt.params, binding, values, packs);
    const bool wasBody = p_.memberTemplateBody_;
    p_.memberTemplateBody_ = false;
    const std::size_t before = p_.lookup_.functions_.size();
    std::vector<std::size_t> uses;
    std::vector<std::size_t> *const wasUses = p_.candidateUses_;
    p_.candidateUses_ = &uses;
    const std::string shape = trialShape(mt, defaulted);
    std::vector<std::string> folded;     // 4d: counted by why; a member template's two layers are 4h's
    if (substitute_ && shape == "a value over the parameters") valueTrial(mt, binding, values, packs, pos, &folded);
    // R5 step 2: the pattern read under the class's binding, its own parameters substituted; a failure drops it with no re-read.
    const Type *formed = nullptr;
    std::string failed;
    bool counted = false;
    try {
        Parser::Trial trial(&p_);
        bool classBound = !mt.layered;     // a class layer over parameters would share the own layer's numbers
        for (std::size_t k = 0; k < mt.classBinding.size(); k++) {     // a class pack is bound by its members ([temp.variadic])
            const Type *c = mt.classBinding[k];
            const bool pack = k < mt.classParams.size() && mt.classParams[k].isPack && k < mt.classPacks.size();
            for (std::size_t m = 0; pack && m < mt.classPacks[k].size(); m++)
                classBound = classBound && mt.classPacks[k][m] != nullptr && !p_.dependentType(mt.classPacks[k][m]);
            classBound = classBound && (pack ? c == nullptr : c != nullptr && !p_.dependentType(c));
        }
        if (substitute_ && classBound && (shape == "types alone" || shape == "a default")) failed = sfinaeSubstituted(mt, binding, values, packs, pos, &formed);
        if (!failed.empty() && !checkBodies_) {
            count(SfinaeFailed);
            p_.candidateUses_ = wasUses;
            p_.memberTemplateBody_ = wasBody;
            return;
        }
        // R5 step 3: a formed one is declared from that signature, its body owed until chosen; under the check the replay runs.
        const Signature *made = formed != nullptr && !checkBodies_ && !p_.patternUses_ && mt.patternPlain && mt.defined
                                ? declareFormedMember(mt, Owed{ binding, values, args, pos }, formed) : nullptr;
        if (made == nullptr) {
            countWhy(SfinaeTrial, "a member template, " + shape);
            counted = true;
            made = instantiateMemberTemplate(mt, binding, values, args, pos);
            if (!failed.empty()) sfinaeReport_["held: differ: a member template's substituted failure, the replay formed it"]++;
            if (formed != nullptr && made != nullptr)
                sfinaeReport_[p_.types_.functionType(made->returns, made->params, made->variadic)->describe() == formed->describe()
                              ? "held: a member template formed as the replay read it" : "held: differ: a member template formed, the replay read another"]++;
        }
        p_.candidateUses_ = wasUses;
        if (made != nullptr) {
            const std::size_t at = static_cast<std::size_t>(made - &p_.lookup_.functions_[0]);
            p_.candidateSpecializations_.push_back(at);
            p_.lookup_.functions_[at].deferredUses.insert(p_.lookup_.functions_[at].deferredUses.end(), uses.begin(), uses.end());
            if (p_.lookup_.functions_[at].used) p_.noteUsed(at);      // already chosen elsewhere: its uses stand
        }
    } catch (const SubstitutionFailure &f) {
        p_.candidateUses_ = wasUses;
        if (!counted) countWhy(SfinaeTrial, "a member template, " + shape);
        if (!failed.empty()) sfinaeReport_[f.why == failed ? "held: a member template, the replay's failure" : "held: a member template, both failed"]++;
        count(SfinaeFailed);
        // This one does not apply - unless it was a refusal, which is a fact about the compiler
        // rather than about this candidate, or **the body failed**, which [temp.deduct]/8 does not
        // forgive: the candidate was formed, and dropping it now leaves a call to nothing.
        if (f.unsupported) p_.src_.fail(f.pos, f.why);
        if (p_.memberTemplateBody_) {
            const std::string display = specializationKey(mt.isConstructor ? mt.ownerLocal : mt.name, args);
            const std::string why = f.why + " - in the instantiation of '" + mt.ownerTag + "::" +
                                    display + "', asked for at " + p_.src_.where(pos);
            // **Its signature stands as a candidate**; the body's error waits for it to be chosen,
            // which pruneUnchosenCandidates asks - a pair<pair<A, B>, C> ranks pair(const pair<U1, U2> &).
            const std::vector<std::size_t> *had = p_.lookup_.overloadsOf(mt.ownerTag + "::" + display);
            std::size_t found = static_cast<std::size_t>(-1);
            for (std::size_t i = 0; had != nullptr && i < had->size(); i++)
                if ((*had)[i] >= before) { found = (*had)[i]; break; }
            if (found == static_cast<std::size_t>(-1)) p_.src_.fail(f.pos, why);
            p_.lookup_.functions_[found].bodyFailure = why;
            p_.lookup_.functions_[found].bodyFailurePos = f.pos;
            memberTemplateMade_[mt.ownerTag + "::" + display + "@" + std::to_string(mt.afterParams)] = found;
            p_.candidateSpecializations_.push_back(found);
        }
    }
    p_.memberTemplateBody_ = wasBody;
}

// R5-e: the class a bound call's chosen function constructs (memberTypeTemporary), or null - Typer::boundCall's and temporaryBuilt's.
const Type *Templates::boundTemporary(std::size_t f) const {
    const Signature &s = p_.lookup_.functions_[f];
    const std::vector<std::size_t> *ctors = s.owner.empty() ? nullptr : p_.lookup_.overloadsOf(Parser::constructorKey(s.owner));
    if (ctors == nullptr || std::find(ctors->begin(), ctors->end(), f) == ctors->end()) return nullptr;
    return p_.lookup_.findTypedef(s.owner);
}

// R5 (m8r5e42): the referents `f`'s reference parameters bind a scalar prvalue argument of `call` by, each a temporary's slot;
// m8r5e81: and a value-initialised class `V()` of no destructor (valueInitBound), map:97's `value_type(k, V())`.
std::vector<const Type *> Templates::prvaluesBound(syntax::NodeId call, std::size_t f, const Bound &b, std::uint32_t first) const {
    const syntax::Tree &st = p_.syntaxTree_;
    const Signature &ctor = p_.lookup_.functions_[f];
    std::vector<const Type *> out;
    for (std::size_t q = 0; q < ctor.params.size() && q + first < st.node(call).count; q++) {
        syntax::NodeId a = st.child(call, static_cast<std::uint32_t>(q + first));
        while (st.node(a).kind == syntax::Kind::Paren && st.node(a).count == 1) a = st.child(a, 0);
        const bool scalarCast = st.node(a).kind == syntax::Kind::Cast && st.node(a).count == 1 && p_.refCastTypes_.count(a.v) == 0;     // `static_cast<rep>(n)`
        if (ctor.params[q]->isReference() && ctor.params[q]->referent()->unqualified()->isScalar() &&
            (argumentCategory(st, a) == 0 || returnsValue(a, b) || scalarCast))
            out.push_back(ctor.params[q]->referent()->unqualified());
    }
    return out;
}

// The call node of `callee` among the binding's calls, or none.
syntax::NodeId Templates::callOf(syntax::NodeId callee, const Bound &b) const {
    for (const std::pair<const std::uint32_t, std::size_t> &c : b.calls)
        if (p_.syntaxTree_.node(syntax::NodeId(c.first)).count != 0 && p_.syntaxTree_.child(syntax::NodeId(c.first), 0).v == callee.v)
            return syntax::NodeId(c.first);
    return syntax::NodeId();
}

// A call whose function the binding chose and which returns no reference: a prvalue ([expr.call]/11).
bool Templates::returnsValue(syntax::NodeId a, const Bound &b) const {
    const syntax::Tree &st = p_.syntaxTree_;
    if (st.node(a).kind == syntax::Kind::Paren && st.node(a).count == 1) return returnsValue(st.child(a, 0), b);
    if (st.node(a).kind != syntax::Kind::Call || st.node(a).count == 0) return false;
    const std::map<std::uint32_t, const Type *>::const_iterator m = b.members.find(st.child(a, 0).v);
    if (m != b.members.end()) return m->second != nullptr && m->second->isFunction() && !m->second->returns()->isReference();
    const std::map<std::uint32_t, std::size_t>::const_iterator c = b.calls.find(a.v);
    return c != b.calls.end() && boundTemporary(c->second) == nullptr && p_.lookup_.functions_[c->second].returns != nullptr &&
           !p_.lookup_.functions_[c->second].returns->isReference();
}

// The classes of the `V()` and `C(x)` arguments of the bound temporary of `cls` that `callee` constructs, in order: their slots precede its own.
std::vector<std::vector<const Type *> > Templates::valueInitArguments(syntax::NodeId callee, const Type *cls, const Substituted &s, const Bound *b) {
    const syntax::Tree &st = p_.syntaxTree_;
    std::vector<std::vector<const Type *> > out;
    for (std::map<std::uint32_t, std::size_t>::const_iterator c = b != nullptr ? b->calls.begin() : std::map<std::uint32_t, std::size_t>::const_iterator();
         b != nullptr && c != b->calls.end(); ++c) {
        const syntax::NodeId call(c->first);
        if (st.node(call).count == 0 || st.child(call, 0).v != callee.v || boundTemporary(c->second) != cls) continue;
        for (std::uint32_t q = 1; q < st.node(call).count; q++) {
            const syntax::NodeId a = st.child(call, q);
            const Type *v = nullptr;
            if (st.node(a).kind == syntax::Kind::Cast && st.node(a).count == 1 && classCastTarget(a, s) != nullptr) v = classCastTarget(a, s)->unqualified();
            else if (st.node(a).kind == syntax::Kind::Cast && st.node(a).count == 0 && p_.refCastTypes_.count(a.v) == 0 && p_.castTypes_.count(a.v) != 0) {
                v = substitute(s, p_.castTypes_.at(a.v), At{ p_.at_ }).type;
                if (v == nullptr || p_.dependentType(v) || v->isReference() || !v->isStructOrUnion()) continue;
                v = v->unqualified();
                const std::map<std::uint32_t, std::size_t>::const_iterator by = b->calls.find(a.v);
                const std::map<std::size_t, DefaultsRead>::const_iterator d = by != b->calls.end() ? defaultsRead_.find(by->second) : defaultsRead_.end();
                if (d != defaultsRead_.end() && !p_.lookup_.functions_[by->second].params.empty()) { out.push_back(d->second.slots); continue; }
            }
            if (v == nullptr) continue;
            out.push_back(std::vector<const Type *>(1, v));
            if (p_.destructorOf(v) != nullptr) out.back().push_back(p_.types_.intType());
        }
    }
    return out;
}

// R5: the defaults `T()` leaves to constructor `f` of `cls`, read once beside the program; null where they leave no group.
const Templates::DefaultsRead *Templates::defaultsOf(std::size_t f, const Type *cls) {
    std::map<std::size_t, DefaultsRead>::iterator d = defaultsRead_.find(f);
    if (d == defaultsRead_.end()) {
        DefaultsRead r;
        r.owner = p_.currentFunction_.empty() ? p_.defaultsOwner_ : p_.currentFunction_;
        r.group = p_.temporaryDefaultsRead(cls, p_.lookup_.functions_[f], p_.lookup_.functions_[f].pos, &r.slots);
        d = defaultsRead_.insert(std::make_pair(f, r)).first;
    }
    return d->second.group.valid() ? &d->second : nullptr;
}

// A default that is itself a `T()` completed from defaults (`Chain(Counted c = Counted())`): the read noted its group under
// the function current then (Parser::noteTemporary); the made body `to` is handed it as well, and what lies within it.
void Templates::defaultsWithin(const DefaultsRead &d, const std::string &to) {
    std::vector<syntax::NodeId> walk(1, d.group);
    while (!walk.empty()) {
        const syntax::NodeId n = walk.back();
        walk.pop_back();
        const std::string node = "|^$tmp:" + std::to_string(n.v);
        const std::map<std::string, syntax::NodeId>::const_iterator own = p_.memberDefaults_.find(d.owner + node);
        if (own != p_.memberDefaults_.end() && p_.memberDefaults_.insert(std::make_pair(to + node, own->second)).second) walk.push_back(own->second);
        for (std::uint32_t i = 0; i < p_.syntaxTree_.node(n).count; i++) walk.push_back(p_.syntaxTree_.child(n, i));
    }
}

// `: m()` by a default constructor of `cls` taking defaults only, public, read once beside the program, none of their temporaries destroyed.
// `slots`: the temporaries their reading lays, less the temporary of `cls` itself and its flag.
const Signature *Templates::defaultedDefault(const Type *cls, std::vector<const Type *> *slots) {
    const Signature *dc = p_.classes_.defaultConstructorOf(cls);
    if (dc == nullptr || dc->params.empty() || dc->access != Access::Public || dc->deleted || dc->fromTemplate || p_.overload_.leastArguments(*dc) != 0) return nullptr;
    const DefaultsRead *d = defaultsOf(static_cast<std::size_t>(dc - &p_.lookup_.functions_[0]), cls);
    if (d == nullptr) return nullptr;
    std::vector<const Type *> own;
    bool skipped = false;
    for (std::size_t q = 0; q < d->slots.size(); q++) {
        if (!skipped && d->slots[q] == cls->unqualified()) {
            skipped = true;
            q += q + 1 < d->slots.size() && p_.destructorOf(d->slots[q]) != nullptr;
            continue;
        }
        if (d->slots[q]->isStructOrUnion() && p_.destructorOf(d->slots[q]) != nullptr) return nullptr;
        own.push_back(d->slots[q]);
    }
    if (!skipped) return nullptr;
    if (slots != nullptr) slots->swap(own);
    return dc;
}

// m8r5e81: `V()` of no operand bound by a `const V &` or (m8r5e83) a `V &&` (pair's `T2 &&`, utility:27) of a class - its
// temporary the lowering's own slot.
bool Templates::valueInitBound(syntax::NodeId a, const Type *param) const {
    const syntax::Tree &st = p_.syntaxTree_;
    if (!param->isReference() || (!param->isRValueReference() && !param->referent()->isConst())) return false;
    const Type *v = param->referent()->unqualified();
    return st.node(a).kind == syntax::Kind::Cast && st.node(a).count == 0 && v->isStructOrUnion();
}

const Type *Templates::temporarySignature(std::size_t f) const {
    const Signature &s = p_.lookup_.functions_[f];
    std::vector<const Type *> ps(1, p_.types_.pointerTo(boundTemporary(f)));
    ps.insert(ps.end(), s.params.begin(), s.params.end());
    return p_.types_.functionType(p_.types_.get(Kind::Void), ps, false);
}

bool Templates::copiesRead(syntax::NodeId call) const {
    for (const std::pair<const std::size_t, std::vector<FrameEvent> > &f : readFrames_)
        for (const FrameEvent &e : f.second)
            if (e.kind == 'I' && e.serial == static_cast<int>(call.v)) return true;
    return false;
}

bool Templates::argumentSlotRead(syntax::NodeId a) const {
    for (const std::pair<const std::size_t, std::vector<FrameEvent> > &f : readFrames_)
        for (const FrameEvent &e : f.second)
            if (e.kind == 'a' && e.argument && e.node == a.v) return true;
    return false;
}

}   // namespace sema
