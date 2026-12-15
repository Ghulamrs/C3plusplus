#include "HealthChecks.h"

#include "Typing.h"
#include "../Source.h"
#include "../parser/Parser.h"

#include <algorithm>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <set>

namespace sema {

namespace {

using syntax::Kind;
using syntax::NodeId;
using syntax::Tree;

// A `Var` node's text is "<type> <name>": the name is the last word, the type the rest.
std::string varName(const std::string &text) {
    const std::size_t sp = text.find_last_of(' ');
    return sp == std::string::npos ? text : text.substr(sp + 1);
}
std::string varType(const std::string &text) {
    const std::size_t sp = text.find_last_of(' ');
    return sp == std::string::npos ? std::string() : text.substr(0, sp);
}

// cppparse's isBuiltinType: a scalar, a pointer or a reference to one, spelled with no class name.
bool builtinType(const std::string &type) {
    static const char *const words[] = { "void", "bool", "char", "short", "int", "long", "float", "double", "signed",
                                         "unsigned", "const", "volatile", "wchar_t", "char16_t", "char32_t" };
    std::string word;
    for (std::size_t i = 0; i <= type.size(); ++i) {
        const char c = i < type.size() ? type[i] : ' ';
        if (c == ' ' || c == '*' || c == '&' || c == '[' || c == ']' || (c >= '0' && c <= '9' && word.empty())) {
            if (!word.empty() && std::find(words, words + sizeof words / sizeof *words, word) == words + sizeof words / sizeof *words)
                return false;
            word.clear();
        } else word += c;
    }
    return true;
}

class Checker {
public:
    Checker(const Tree &t, const Source &s, std::vector<HealthFinding> &out, const Typer *typer)
        : t_(t), s_(s), out_(out), typer_(typer) {}
    void function(NodeId fn);
private:
    void add(int severity, const char *code, std::size_t pos, const std::string &message, const std::string &detail = "") {
        const Source::Place p = s_.locate(pos);
        const std::vector<std::string> &files = s_.files();
        HealthFinding f;
        f.severity = severity; f.code = code; f.message = message; f.line = p.line; f.detail = detail;
        f.file = p.file >= 0 && static_cast<std::size_t>(p.file) < files.size() ? files[static_cast<std::size_t>(p.file)] : std::string();
        out_.push_back(f);
    }
    void names(NodeId id, std::set<std::string> &used) const;
    void locals(NodeId id, std::vector<NodeId> &out) const;
    void statements(NodeId id);
    bool throws(NodeId id) const;
    void returns(NodeId fn, NodeId body, const std::vector<NodeId> &params);
    void returnsIn(NodeId id, int &values, bool &threw) const;
    const Tree &t_;
    const Source &s_;
    std::vector<HealthFinding> &out_;
    const Typer *typer_;
    std::string name_;
};

void Checker::names(NodeId id, std::set<std::string> &used) const {
    if (t_.node(id).kind == syntax::Kind::Name) used.insert(t_.text(id));
    for (std::uint32_t i = 0; i < t_.node(id).count; ++i) names(t_.child(id, i), used);
}

void Checker::locals(NodeId id, std::vector<NodeId> &out) const {
    const syntax::Kind k = t_.node(id).kind;
    if (k == syntax::Kind::Lambda || k == syntax::Kind::Catch) return;
    if (k == syntax::Kind::Var) out.push_back(id);
    for (std::uint32_t i = 0; i < t_.node(id).count; ++i) locals(t_.child(id, i), out);
}

bool Checker::throws(NodeId id) const {
    const syntax::Kind k = t_.node(id).kind;
    if (k == syntax::Kind::Throw) return true;
    if (k == syntax::Kind::Try || k == syntax::Kind::Lambda) return false;
    for (std::uint32_t i = 0; i < t_.node(id).count; ++i) if (throws(t_.child(id, i))) return true;
    return false;
}

// W153-W157: what cppparse's body parser notes, at the statement it notes it.
void Checker::statements(NodeId id) {
    const auto &n = t_.node(id);
    const std::uint32_t parts = n.count;
    if ((n.kind == syntax::Kind::If || n.kind == syntax::Kind::While) && parts >= 1) {
        const char *word = n.kind == syntax::Kind::If ? "if" : "while";
        const NodeId cond = t_.child(id, 0);
        if (t_.node(cond).kind == syntax::Kind::Assign && t_.text(cond) == "=")
            add(1, "W153", t_.node(cond).loc, std::string("assignment '=' inside the ") + word + " condition (did you mean '=='?)");
        if (parts >= 2 && t_.node(t_.child(id, 1)).kind == syntax::Kind::Null)
            add(1, "W154", t_.node(t_.child(id, 1)).loc, std::string("';' directly after ") + word + " (...): the " + word +
                " controls an empty statement");
    }
    if (n.kind == syntax::Kind::For && parts >= 1 && t_.node(t_.child(id, parts - 1)).kind == syntax::Kind::Null)
        add(1, "W154", t_.node(t_.child(id, parts - 1)).loc, "';' directly after for (...): the for controls an empty statement");
    if (n.kind == syntax::Kind::Block) {
        bool ended = false;
        for (std::uint32_t i = 0; i < parts; ++i) {
            const NodeId c = t_.child(id, i);
            const syntax::Kind k = t_.node(c).kind;
            if (k == syntax::Kind::Case || k == syntax::Kind::Default || k == syntax::Kind::Label) { ended = false; continue; }
            if (ended && k != syntax::Kind::Null) {
                add(1, "W157", t_.node(c).loc, "statement after return/throw/break/continue can never run");
                break;
            }
            ended = k == syntax::Kind::Return || k == syntax::Kind::Break || k == syntax::Kind::Continue || k == syntax::Kind::Goto ||
                    (k == syntax::Kind::ExprStmt && t_.node(c).count == 1 && t_.node(t_.child(c, 0)).kind == syntax::Kind::Throw);
        }
    }
    if (n.kind == syntax::Kind::Try) {
        bool all = false;
        for (std::uint32_t i = 0; i < parts; ++i) {
            const NodeId c = t_.child(id, i);
            if (t_.node(c).kind != syntax::Kind::Catch) continue;
            if (all) add(0, "E156", t_.node(c).loc, "catch handler placed after catch (...) can never run", "catch (...) must be the last handler");
            if (t_.text(c) == "...") { all = true; continue; }
            if (t_.node(c).count >= 1 && t_.node(t_.child(c, 0)).kind == syntax::Kind::Var) {
                const std::string type = varType(t_.text(t_.child(c, 0)));
                if (type.find('&') == std::string::npos && type.find('*') == std::string::npos && !builtinType(type))
                    add(1, "W155", t_.node(c).loc, "exception caught by value: catch (" + type + "); catch by const reference instead",
                        "catching by value slices derived exceptions and copies the object");
            }
        }
    }
    for (std::uint32_t i = 0; i < parts; ++i) if (t_.node(t_.child(id, i)).kind != syntax::Kind::Lambda) statements(t_.child(id, i));
}

// W147, W150, W151, W152 and the statements' rules for one function with a body.
void Checker::function(NodeId fn) {
    const auto &n = t_.node(fn);
    name_ = t_.text(fn);
    std::vector<NodeId> params;
    NodeId body;
    std::set<std::string> used;
    for (std::uint32_t i = 0; i < n.count; ++i) {
        const NodeId c = t_.child(fn, i);
        const syntax::Kind k = t_.node(c).kind;
        if (k == syntax::Kind::Var && !body.valid()) params.push_back(c);
        else if (k == syntax::Kind::Block) body = c;
        if (k != syntax::Kind::Var) names(c, used);
    }
    if (!body.valid()) return;
    const std::string bare = name_.substr(name_.rfind(':') == std::string::npos ? 0 : name_.rfind(':') + 1);
    if (!bare.empty() && bare[0] == '~' && throws(body))
        add(1, "W147", n.loc, "destructor " + name_ + " throws; an exception leaving a destructor during unwinding terminates the program");
    std::vector<NodeId> vars;
    locals(body, vars);
    const bool empty = vars.empty() && used.empty() && t_.node(body).count == 0;
    if (!empty && bare != "main")
        for (NodeId p : params) {
            const std::string pn = varName(t_.text(p));     // an unnamed one's text is its type alone
            const bool unnamed = pn.empty() || varType(t_.text(p)).empty() || builtinType(pn);
            if (!unnamed && used.count(pn) == 0) add(1, "W150", n.loc, "parameter " + pn + " of " + name_ + " is never used");
        }
    for (NodeId v : vars) {
        const std::string vn = varName(t_.text(v));
        if (vn.empty()) continue;
        const bool builtin = builtinType(varType(t_.text(v)));
        if (used.count(vn) == 0)
            add(builtin ? 1 : 2, "W151", t_.node(v).loc, "local variable " + vn + " in " + name_ + " is never used",
                builtin ? "" : "an object of class type may be intentional (RAII guard); otherwise remove it");
        for (NodeId p : params)
            if (varName(t_.text(p)) == vn) add(1, "W152", t_.node(v).loc, "local variable " + vn + " shadows a parameter of " + name_);
    }
    statements(body);
    if (typer_ != nullptr) returns(fn, body, params);
}

void Checker::returnsIn(NodeId id, int &values, bool &threw) const {
    const syntax::Kind k = t_.node(id).kind;
    if (k == syntax::Kind::Lambda) return;
    if (k == syntax::Kind::Return && t_.node(id).count != 0) values++;
    if (k == syntax::Kind::Throw) threw = true;
    for (std::uint32_t i = 0; i < t_.node(id).count; ++i) returnsIn(t_.child(id, i), values, threw);
}

// W140, W141: the return type is the one the parser declared the function with, a constructor's none.
void Checker::returns(NodeId fn, NodeId body, const std::vector<NodeId> &params) {
    const TypeId r = typer_->declaredReturn(fn);
    const std::string rt = r.valid() && !typer_->isConstructor(fn) ? typer_->spelled(r) : std::string();
    const std::string bare = name_.substr(name_.rfind(':') == std::string::npos ? 0 : name_.rfind(':') + 1);
    if (rt.empty() || bare.empty() || bare[0] == '~' || bare.compare(0, 9, "operator ") == 0) return;
    int values = 0;
    bool threw = false;
    returnsIn(body, values, threw);
    std::string written;
    for (NodeId p : params) written += (written.empty() ? "" : ", ") + t_.text(p);
    if (rt != "void" && bare != "main" && values == 0 && !threw)
        add(1, "W140", t_.node(fn).loc, name_ + "(" + written + ") returns " + rt + " but has no \"return <value>;\"",
            "falling off the end of a non-void function is undefined behaviour");
    if (rt == "void" && values > 0) add(1, "W141", t_.node(fn).loc, name_ + " is void but returns a value");
}

HealthFinding finding(const Source &src, int severity, const char *code, std::size_t pos, const std::string &message,
                      const std::string &detail) {
    const Source::Place p = src.locate(pos);
    HealthFinding f;
    f.severity = severity; f.code = code; f.message = message; f.line = p.line; f.detail = detail;
    f.file = p.file >= 0 && static_cast<std::size_t>(p.file) < src.files().size() ? src.files()[static_cast<std::size_t>(p.file)] : std::string();
    return f;
}

std::string bareOf(const std::string &n) { return n.substr(n.rfind(':') == std::string::npos ? 0 : n.rfind(':') + 1); }

// A written member as cppparse's FunctionInfo holds it: its key is name, parameter types and const.
struct Method {
    const Signature *s;
    std::string owner, bare, params;
    bool pure;
    std::string key() const { return bare + "(" + params + ")" + (s->constThis ? "c" : ""); }
    std::string list() const { return owner + "::" + bare + "(" + params + ")" + (s->constThis ? " const" : ""); }
};

// cppparse's collectVirtuals: the class's virtuals, then each direct base's, depth first.
void virtualsOf(const Type *cls, const std::map<std::string, std::vector<Method> > &own, std::vector<Method> &out, int depth) {
    if (cls == nullptr || depth > 32) return;
    const auto it = own.find(cls->tag());
    if (it != own.end()) for (const Method &m : it->second) if (m.s->isVirtual) out.push_back(m);
    for (const Type::BaseSpec *b : cls->directBases()) virtualsOf(b->type, own, out, depth + 1);
}

}   // namespace

// W125, W128, I127 over every written class (cppparse's checkClasses); a class's line is its first member's, as no
// record of the class keeps its head's position, and a pure virtual is one its own vtable still holds as pure.
void Typer::healthClasses(const Source &src, std::vector<HealthFinding> &out) const {
    std::map<std::string, std::vector<Method> > own;
    for (const Signature &s : p_.lookup_.functions_) {
        if (s.owner.empty() || s.owner.find('<') != std::string::npos || s.implicit || s.fromTemplate) continue;
        Method m;
        m.s = &s; m.owner = s.owner; m.bare = bareOf(s.name); m.pure = false;
        for (const Type *p : s.params) m.params += (m.params.empty() ? "" : ", ") + p->describe();
        const auto vt = p_.classes_.vtables_.find(s.owner);
        if (s.isVirtual && vt != p_.classes_.vtables_.end())
            for (const VSlot &v : vt->second) {
                std::string ps;
                for (const Type *p : v.params) ps += (ps.empty() ? "" : ", ") + p->describe();
                if (v.pure && v.name == m.bare && v.constThis == s.constThis && ps == m.params) m.pure = true;
            }
        own[s.owner].push_back(m);
    }
    std::vector<const Type *> classes;
    std::set<std::string> seen, derived;
    for (std::uint32_t i = 1; i <= p_.types_.typeCount(); ++i) {
        const Type *t = p_.types_.type(TypeId(i));
        if (t == nullptr || !t->isStructOrUnion() || own.count(t->tag()) == 0 || !seen.insert(t->tag()).second) continue;
        classes.push_back(t);
        for (const Type::BaseSpec *b : t->directBases()) derived.insert(b->type->tag());
    }
    for (const Type *t : classes) {
        std::set<const Type *> once;     // a repeated base (E121) leaves the class half read: no rule may judge it
        bool repeated = false;
        for (const Type::BaseSpec *b : t->directBases()) repeated = repeated || !once.insert(b->type).second;
        if (repeated) continue;
        const std::vector<Method> &methods = own[t->tag()];
        std::size_t head = methods.front().s->pos;
        const Method *dtor = nullptr;
        bool hasVirtual = false, ownPure = false;
        std::vector<Method> all, bases;
        virtualsOf(t, own, all, 0);
        for (const Type::BaseSpec *b : t->directBases()) virtualsOf(b->type, own, bases, 0);
        for (const Method &m : methods) {     // an override is virtual here, but cppparse's isVirtual is the keyword's
            head = std::min(head, m.s->pos);
            if (!m.bare.empty() && m.bare[0] == '~') dtor = &m;
            bool inBase = false;
            for (const Method &b : bases) inBase = inBase || b.key() == m.key();
            hasVirtual = hasVirtual || (m.s->isVirtual && !inBase);
            ownPure = ownPure || m.pure;
        }
        bool baseDtor = false;
        for (const Method &m : all) baseDtor = baseDtor || m.bare[0] == '~';
        if (hasVirtual && (dtor == nullptr || !dtor->s->isVirtual) && !baseDtor)
            out.push_back(finding(src, derived.count(t->tag()) != 0 ? 1 : 2, "W125", dtor != nullptr ? dtor->s->pos : head,
                                  t->tag() + " has virtual methods but " + (dtor != nullptr ? "a non-virtual" : "no virtual") + " destructor",
                                  derived.count(t->tag()) != 0 ? "derived classes exist: deleting through a base pointer skips their destructors"
                                  : "deleting a derived object through a pointer to this class would be undefined behaviour"));
        if (t->directBases().empty()) continue;
        const std::string cls = bareOf(t->tag());
        for (const Method &m : methods) {
            if (m.bare == cls || m.bare[0] == '~' || m.bare.compare(0, 8, "operator") == 0 || m.s->isStaticMember) continue;
            const Method *same = nullptr;
            bool overrides = false;
            for (const Method &b : bases) {
                if (b.bare != m.bare || b.bare[0] == '~') continue;
                same = &b;
                if (b.key() == m.key()) { overrides = true; break; }
            }
            if (same != nullptr && !overrides)
                out.push_back(finding(src, 1, "W128", m.s->pos, m.list() + " hides the virtual " + same->list() + " instead of overriding it",
                                      "the parameter list or const-ness differs; calls through a base pointer will not reach this method"));
        }
        if (ownPure) continue;
        std::vector<std::string> missing;
        for (const Method &pv : bases) {
            if (!pv.pure) continue;
            bool done = false;
            for (const Method &m : methods) done = done || (!m.pure && m.key() == pv.key());
            for (const Method &o : bases) done = done || (!o.pure && o.key() == pv.key() && o.owner != pv.owner);
            if (!done && std::find(missing.begin(), missing.end(), pv.list()) == missing.end()) missing.push_back(pv.list());
        }
        std::string list;
        for (const std::string &m : missing) list += (list.empty() ? "" : ", ") + m;
        if (!missing.empty()) out.push_back(finding(src, 2, "I127", head, t->tag() + " is abstract: it does not implement " + list,
                                                    "objects of this class cannot be created until every pure virtual method is implemented"));
    }
}

const std::vector<Signature> &Typer::functionTable() const { return p_.lookup_.functions_; }
std::string Typer::spelled(TypeId t) const { return p_.types_.type(t) != nullptr ? p_.types_.type(t)->describe() : std::string(); }

std::vector<HealthFinding> healthChecks(const syntax::Tree &tree, const Source &src, const std::vector<std::string> &missing,
                                        const Typer *typer) {
    std::vector<HealthFinding> out;
    for (const std::string &m : missing) {
        const std::size_t name = m.rfind(':'), line = m.rfind(':', name - 1);
        HealthFinding f;
        f.severity = 0; f.code = "E100"; f.file = m.substr(0, line); f.line = std::atoi(m.c_str() + line + 1);
        f.message = "include file not found: #include \"" + m.substr(name + 1) + "\"";
        f.detail = "searched next to the including file and in the project include directories";
        out.push_back(f);
    }
    Checker c(tree, src, out, typer);
    for (std::size_t i = 1; i <= tree.size(); ++i) {
        const auto &n = tree.node(NodeId(static_cast<std::uint32_t>(i)));
        if (n.kind == syntax::Kind::Function && !n.dead && !n.pattern) c.function(NodeId(static_cast<std::uint32_t>(i)));
    }
    return out;
}

void healthFunctions(const syntax::Tree &tree, const Source &src, std::vector<HealthFunction> &out) {
    for (std::size_t i = 1; i <= tree.size(); ++i) {
        const NodeId id(static_cast<std::uint32_t>(i));
        const auto &n = tree.node(id);
        if (n.kind != syntax::Kind::Function || n.dead || n.pattern || n.hasParent) continue;
        HealthFunction f;
        f.name = tree.text(id); f.arity = 0; f.defined = false; f.refused = false;
        for (std::uint32_t k = 0; k < n.count; ++k) {
            const NodeId c = tree.child(id, k);
            if (tree.node(c).kind == syntax::Kind::Block) f.defined = true;
            if (tree.node(c).kind != syntax::Kind::Var || f.defined) continue;
            f.params += (f.arity++ != 0 ? ", " : "") + tree.text(c);
        }
        const Source::Place p = src.locate(n.loc);
        f.line = p.line;
        f.file = p.file >= 0 && static_cast<std::size_t>(p.file) < src.files().size() ? src.files()[static_cast<std::size_t>(p.file)] : std::string();
        out.push_back(f);
    }
}

// cppparse skips an implicit, deleted or private-copy one; a pure virtual has no flag here, so no undefined virtual is said.
// A class template's members are in the table only as a specialization's, whose bodies are made where called: none said.
void healthMembers(const Typer &typer, const Source &src, std::vector<HealthFunction> &out) {
    for (const Signature &s : typer.functionTable()) {
        if (s.owner.empty() || s.owner.find('<') != std::string::npos || s.implicit || s.deleted || s.fromTemplate ||
            (s.isVirtual && !s.defined)) continue;
        const std::string bare = s.name.substr(s.name.rfind(':') == std::string::npos ? 0 : s.name.rfind(':') + 1);
        const std::string cls = s.owner.substr(s.owner.rfind(':') == std::string::npos ? 0 : s.owner.rfind(':') + 1);
        if (s.access == Access::Private && (bare == cls.substr(0, cls.find('<')) || bare == "operator=")) continue;
        HealthFunction f;
        f.name = s.owner + "::" + bare;     // the table keys a constructor by its class's name alone
        for (const Type *p : s.params) f.params += (f.params.empty() ? "" : ", ") + p->describe();
        f.arity = s.params.size(); f.defined = s.defined; f.refused = false; f.member = true; f.constThis = s.constThis;
        const Source::Place p = src.locate(s.pos);
        f.line = p.line;
        f.file = p.file >= 0 && static_cast<std::size_t>(p.file) < src.files().size() ? src.files()[static_cast<std::size_t>(p.file)] : std::string();
        out.push_back(f);
    }
}

// A declaration is defined where any unit defines its name, unqualified, with as many parameters: the parser's
// descriptions of a parameter's type are not the ones written, and a namespace qualifies one spelling and not the other.
// A refused unit's bodiless function may be a definition whose body was refused: it counts as one.
std::vector<HealthFinding> healthProject(const std::vector<HealthFunction> &functions) {
    std::set<std::string> defined, seen;
    auto key = [](const HealthFunction &f) {     // a member by its qualified name and const, which the table spells alike
        const std::size_t colon = f.member ? std::string::npos : f.name.rfind(':');
        return (f.member ? "m:" : "") + (colon == std::string::npos ? f.name : f.name.substr(colon + 1)) + "/" +
               std::to_string(f.arity) + (f.constThis ? "c" : "");
    };
    for (const HealthFunction &f : functions) if (f.defined || f.refused) defined.insert(key(f));
    std::vector<HealthFinding> out;
    for (const HealthFunction &f : functions) {
        if (f.defined || defined.count(key(f)) != 0 || !seen.insert(f.file + ":" + std::to_string(f.line)).second) continue;
        HealthFinding h;
        h.severity = 1; h.code = f.member ? "W132" : "W133"; h.file = f.file; h.line = f.line;
        h.message = f.name + "(" + f.params + ")" + (f.constThis ? " const" : "") + " is declared but no definition was found";
        if (f.member) h.detail = "calling it gives an unresolved external at link time";
        out.push_back(h);
    }
    return out;
}

namespace {

std::string escaped(const std::string &s) {
    std::string out;
    for (char c : s)
        out += c == '&' ? "&amp;" : c == '<' ? "&lt;" : c == '>' ? "&gt;" : c == '"' ? "&quot;" : std::string(1, c);
    return out;
}

// cppparse's style sheet, the rules its Health section uses.
const char *const healthCss =
    "body{font-family:'Segoe UI',Arial,sans-serif;margin:0;background:#f7f8fa;color:#222}"
    "header{background:#1f3a5f;color:#fff;padding:18px 28px}header h1{margin:0 0 6px 0;font-size:22px}header .dim{color:#cfd8e6}"
    "nav{position:sticky;top:0;background:#fff;border-bottom:1px solid #ddd;padding:8px 28px;z-index:2;font-size:14px}"
    "nav a{margin-right:16px;color:#1f3a5f;text-decoration:none}nav a:hover{text-decoration:underline}"
    "main{padding:20px 28px;max-width:1600px}section{margin-bottom:36px}h2{border-bottom:2px solid #1f3a5f;padding-bottom:4px;margin-top:30px}"
    "table{border-collapse:collapse;width:100%;background:#fff;font-size:13px;margin:6px 0}"
    "th,td{border:1px solid #ddd;padding:4px 8px;vertical-align:top;text-align:left}th{background:#eef2f7}"
    ".cards{display:flex;flex-wrap:wrap;gap:12px}.card{background:#fff;border:1px solid #ddd;border-radius:6px;padding:10px 16px;min-width:150px}"
    ".card b{display:block;font-size:24px;color:#1f3a5f}.card span{font-size:12px;color:#555}"
    ".warn{color:#b03030}.ok{color:#2a7a2a}.dim{color:#777}@media print{nav{display:none}}";

// renderHtmlReport's page, its Health section alone: the cards, then Visual Studio's Error List columns.
std::string healthHtml(const std::string &input, const std::vector<HealthFinding> &findings, const int counts[3]) {
    static const char *const names[] = { "error", "warning", "info" }, *const classes[] = { "warn", "", "dim" };
    std::string s = "<!DOCTYPE html>\n<html lang=\"en\"><head><meta charset=\"utf-8\"><meta name=\"viewport\" content=\"width=device-width, "
                    "initial-scale=1\"><title>" + escaped(input) + " - cppparse report</title><style>" + healthCss +
                    "</style></head><body>\n<header><h1>" + escaped(input) + " &mdash; C++ project report</h1><div class=\"dim\">"
                    "Generated by cxx3 --health. Input: " + escaped(input) + "</div></header>\n<nav><a href=\"#health\">Health</a></nav>\n<main>\n";
    s += "<section id=\"health\"><h2>Health</h2><div class=\"cards\"><div class=\"card\"><b class=\"warn\">" + std::to_string(counts[0]) +
         "</b><span>errors</span></div><div class=\"card\"><b style=\"color:#c07a00\">" + std::to_string(counts[1]) +
         "</b><span>warnings</span></div><div class=\"card\"><b class=\"dim\">" + std::to_string(counts[2]) + "</b><span>info</span></div></div>";
    if (findings.empty()) s += "<p class=\"ok\">no findings</p>";
    else {
        s += "<table><tr><th>Severity</th><th>Code</th><th>Description</th><th>Project</th><th>File</th><th>Line</th></tr>";
        for (const HealthFinding &f : findings)
            s += std::string("<tr><td class=\"") + classes[f.severity] + "\">" + names[f.severity] + "</td><td>" + f.code + "</td><td>" +
                 escaped(f.message) + (f.detail.empty() ? "" : "<br><span class=\"dim\">" + escaped(f.detail) + "</span>") + "</td><td>1&gt;" + escaped(input) + "</td><td>" +
                 escaped(f.file.compare(0, 2, "./") == 0 ? f.file.substr(2) : f.file) + "</td><td>" + std::to_string(f.line) + "</td></tr>";
        s += "</table>";
    }
    return s + "<p class=\"dim\">E = will not compile or link, W = likely bug or risky construct, I = worth knowing.</p></section>\n</main></body></html>\n";
}

// renderPdfReport's writer: A4 points, the standard base fonts, one stream per page; F1 Courier, F2 Helvetica, F3 its bold.
const double pageW = 595.0, pageH = 842.0, margin = 40.0;
const std::size_t columns = 107;

std::string num(double v) {
    char b[32];
    std::snprintf(b, sizeof b, "%.2f", v);
    return b;
}

std::string textAt(const char *font, double size, double x, double y, const std::string &text) {
    std::string e;
    for (char c : text) {
        const unsigned char u = static_cast<unsigned char>(c);
        e += c == '(' || c == ')' || c == '\\' ? std::string("\\") + c : u < 32 || u > 126 ? std::string("?") : std::string(1, c);
    }
    return "BT /" + std::string(font) + " " + num(size) + " Tf 1 0 0 1 " + num(x) + " " + num(y) + " Tm (" + e + ") Tj ET\n";
}

// wrapLines: a line past the page's columns goes on under an indent of its own plus two, at most twenty.
void wrapped(const std::string &text, std::vector<std::string> &out) {
    std::size_t at = 0;
    while (at < text.size()) {
        std::size_t end = text.find('\n', at);
        if (end == std::string::npos) end = text.size();
        std::string e;
        for (std::size_t i = at; i < end; ++i) e += text[i] == '\t' ? std::string(4, ' ') : std::string(1, text[i]);
        at = end + 1;
        if (e.size() <= columns) { out.push_back(e); continue; }
        const std::size_t indent = e.find_first_not_of(' ');
        const std::string pad(std::min<std::size_t>(indent + 2, 20), ' ');
        out.push_back(e.substr(0, columns));
        for (std::size_t p = columns; p < e.size(); p += columns - pad.size()) out.push_back(pad + e.substr(p, columns - pad.size()));
    }
}

// The title page and the text report's pages; cppparse's diagram pages and totals are its project report's.
std::string healthPdf(const std::string &input, const std::vector<std::string> &inputs, const std::string &text) {
    std::vector<std::string> pages;
    std::string first = textAt("F3", 20, margin, pageH - 90, input) +
                        textAt("F2", 12, margin, pageH - 110, "C++ health report generated by cxx3 --health");
    double y = pageH - 150;
    for (const std::string &in : inputs) { first += textAt("F1", 9, margin, y, "input: " + in); y -= 12; }
    y -= 10;
    first += textAt("F3", 12, margin, y, "Contents");
    first += textAt("F2", 10, margin + 10, y - 18, "Health findings");
    pages.push_back(first);
    std::vector<std::string> lines;
    wrapped(text, lines);
    const std::size_t perPage = static_cast<std::size_t>((pageH - margin - 45) / 10.0);
    for (std::size_t start = 0; start < lines.size(); start += perPage) {
        std::string s;
        y = pageH - margin;
        for (std::size_t i = start; i < lines.size() && i < start + perPage; ++i, y -= 10.0)
            if (!lines[i].empty()) s += textAt("F1", 8, margin, y, lines[i]);
        pages.push_back(s);
    }
    std::vector<std::string> objs;
    objs.push_back("<< /Type /Catalog /Pages 2 0 R >>");
    std::string kids;
    for (std::size_t i = 0; i < pages.size(); ++i) kids += std::to_string(7 + 2 * i) + " 0 R ";
    objs.push_back("<< /Type /Pages /Kids [" + kids + "] /Count " + std::to_string(pages.size()) + " >>");
    static const char *const fonts[] = { "Courier", "Helvetica", "Helvetica-Bold", "Courier-Bold" };
    for (const char *f : fonts) objs.push_back(std::string("<< /Type /Font /Subtype /Type1 /BaseFont /") + f + " >>");
    for (std::size_t i = 0; i < pages.size(); ++i) {
        const std::string body = pages[i] + textAt("F2", 8, margin, 25, input + " - cppparse report  -  page " + std::to_string(i + 1) +
                                 " of " + std::to_string(pages.size())) + "0.6 G " + num(margin) + " 34 m " + num(pageW - margin) + " 34 l S\n";
        objs.push_back("<< /Type /Page /Parent 2 0 R /MediaBox [0 0 " + num(pageW) + " " + num(pageH) + "] /Resources << /Font << /F1 3 0 R"
                       " /F2 4 0 R /F3 5 0 R /F4 6 0 R >> >> /Contents " + std::to_string(8 + 2 * i) + " 0 R >>");
        objs.push_back("<< /Length " + std::to_string(body.size()) + " >>\nstream\n" + body + "\nendstream");
    }
    std::string out = "%PDF-1.4\n%\xE2\xE3\xCF\xD3\n";
    std::vector<std::size_t> offsets;
    for (std::size_t i = 0; i < objs.size(); ++i) {
        offsets.push_back(out.size());
        out += std::to_string(i + 1) + " 0 obj\n" + objs[i] + "\nendobj\n";
    }
    const std::size_t xref = out.size();
    out += "xref\n0 " + std::to_string(objs.size() + 1) + "\n0000000000 65535 f \n";
    for (std::size_t o : offsets) {
        const std::string d = std::to_string(o);
        out += std::string(d.size() < 10 ? 10 - d.size() : 0, '0') + d + " 00000 n \n";
    }
    return out + "trailer\n<< /Size " + std::to_string(objs.size() + 1) + " /Root 1 0 R >>\nstartxref\n" + std::to_string(xref) + "\n%%EOF\n";
}

}   // namespace

std::string healthReport(const std::vector<std::string> &inputs, std::vector<HealthFinding> findings, const std::string &format) {
    std::stable_sort(findings.begin(), findings.end(), [](const HealthFinding &a, const HealthFinding &b) {
        return a.severity != b.severity ? a.severity < b.severity : a.file != b.file ? a.file < b.file : a.line != b.line ?
               a.line < b.line : a.code != b.code ? a.code < b.code : a.message < b.message;
    });
    std::vector<HealthFinding> once;     // a row two units produce is written once
    for (const HealthFinding &f : findings)
        if (once.empty() || once.back().code != f.code || once.back().file != f.file || once.back().line != f.line ||
            once.back().message != f.message) once.push_back(f);
    findings.swap(once);
    static const char *const names[] = { "error", "warning", "info" };
    int counts[3] = { 0, 0, 0 };
    for (const HealthFinding &f : findings) counts[f.severity]++;
    const std::string rule(78, '=');
    std::string input;
    for (const std::string &in : inputs) input += (input.empty() ? "" : " ") + in;
    if (format == "html") return healthHtml(input, findings, counts);
    std::string s = rule + "\ncppparse health report: " + input + "\nInput: " + input + "\n" + rule + "\n\n";
    s += "errors " + std::to_string(counts[0]) + ", warnings " + std::to_string(counts[1]) + ", info " + std::to_string(counts[2]) +
         "   (E = will not compile or link, W = likely bug or risky construct, I = worth knowing)\n";
    if (findings.empty()) s += "    no findings\n";
    int last = -1;
    for (const HealthFinding &f : findings) {
        if (f.severity != last) { s += std::string("\n--- ") + names[f.severity] + "s ---\n"; last = f.severity; }
        s += "1>" + (f.file.compare(0, 2, "./") == 0 ? f.file.substr(2) : f.file) + "(" + std::to_string(f.line) + "): " + names[f.severity] + " " + f.code + ": " + f.message + "\n";
        if (!f.detail.empty()) s += "1>    " + f.detail + "\n";
    }
    return format == "pdf" ? healthPdf(input, inputs, s) : s;
}

}   // namespace sema
