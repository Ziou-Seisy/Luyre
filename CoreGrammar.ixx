export module CoreGrammar;

import Lexer;
import LogMsg;
import Rule;
import <cstddef>;
import <cstdint>;
import <memory>;
import <string>;
import <utility>;
import <vector>;

using P = std::shared_ptr<Pattern>;
using R = std::shared_ptr<Rule>;

static bool isName(const Token &t) {
	if (t.kind != TokenKind::Text || t.text.empty()) return false;
	char c = t.text[0];
	return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
}

static bool isStringTok(const Token &t) {
	return t.kind == TokenKind::String;
}

static bool isNumber(const Token &t) {
	if (t.kind != TokenKind::Text || t.text.empty()) return false;
	char c = t.text[0];
	return c >= '0' && c <= '9';
}

static bool isNotSemi(const Token &t) {
	return t.text != ";";
}

static std::vector<R> g_funcBody;
static std::vector<R> g_classBody;
static R g_ruleBodyLine;

struct PNode {
	enum class K : std::uint8_t { Lit, Ref, Seq, Alt, Rep };
	K kind = K::Seq;
	std::string text;
	std::vector<PNode> subs;
	std::size_t min = 0;
	std::size_t max = std::string::npos;
};

static bool parseBody(const std::vector<Token> &toks, PNode &out, std::size_t &pos);
static bool parseAlt(const std::vector<Token> &toks, PNode &out, std::size_t &pos);
static bool parseSeq(const std::vector<Token> &toks, PNode &out, std::size_t &pos);
static bool parseAtom(const std::vector<Token> &toks, PNode &out, std::size_t &pos);
static P buildPattern(const PNode &n);

static bool parseBody(const std::vector<Token> &toks, PNode &out, std::size_t &pos) {
	if (!parseAlt(toks, out, pos)) return false;
	return pos == toks.size();
}

static bool parseAlt(const std::vector<Token> &toks, PNode &out, std::size_t &pos) {
	std::vector<PNode> alts;
	PNode first;
	if (!parseSeq(toks, first, pos)) return false;
	alts.push_back(std::move(first));
	while (pos < toks.size() && toks[pos].kind == TokenKind::Text && toks[pos].text == "|") {
		pos++;
		PNode next;
		if (!parseSeq(toks, next, pos)) return false;
		alts.push_back(std::move(next));
	}
	if (alts.size() == 1) {
		out = std::move(alts[0]);
		return true;
	}
	out.kind = PNode::K::Alt;
	out.subs = std::move(alts);
	return true;
}

static bool parseSeq(const std::vector<Token> &toks, PNode &out, std::size_t &pos) {
	std::vector<PNode> seq;
	while (pos < toks.size()) {
		const Token &t = toks[pos];
		if (t.kind == TokenKind::Text && (t.text == "|" || t.text == ")")) break;
		PNode atom;
		if (!parseAtom(toks, atom, pos)) return false;
		while (pos < toks.size() && toks[pos].kind == TokenKind::Text && (toks[pos].text == "*" || toks[pos].text == "?")) {
			PNode rep;
			rep.kind = PNode::K::Rep;
			rep.subs.push_back(std::move(atom));
			rep.min = 0;
			rep.max = toks[pos].text == "*" ? std::string::npos : 1;
			atom = std::move(rep);
			pos++;
		}
		seq.push_back(std::move(atom));
	}
	if (seq.size() == 1) {
		out = std::move(seq[0]);
		return true;
	}
	out.kind = PNode::K::Seq;
	out.subs = std::move(seq);
	return true;
}

static bool parseAtom(const std::vector<Token> &toks, PNode &out, std::size_t &pos) {
	const Token &t = toks[pos];
	if (t.kind == TokenKind::String) {
		out.kind = PNode::K::Lit;
		out.text = t.text;
		pos++;
		return true;
	}
	if (t.kind == TokenKind::Text && t.text == "(") {
		pos++;
		PNode inner;
		if (!parseAlt(toks, inner, pos)) return false;
		if (pos >= toks.size() || toks[pos].kind != TokenKind::Text || toks[pos].text != ")") return false;
		pos++;
		out = std::move(inner);
		return true;
	}
	if (t.kind == TokenKind::Text && isName(t)) {
		out.kind = PNode::K::Ref;
		out.text = t.text;
		pos++;
		return true;
	}
	return false;
}

static P buildPattern(const PNode &n) {
	switch (n.kind) {
		case PNode::K::Lit:
			return Tok(n.text);
		case PNode::K::Ref:
			return Ref(n.text);
		case PNode::K::Seq:
		{
			std::vector<P> subs;
			for (const auto &c : n.subs) subs.push_back(buildPattern(c));
			return Seq(std::move(subs));
		}
		case PNode::K::Alt:
		{
			std::vector<P> subs;
			for (const auto &c : n.subs) subs.push_back(buildPattern(c));
			return Alt(std::move(subs));
		}
		case PNode::K::Rep:
		{
			P sub = n.subs.empty() ? Seq({}) : buildPattern(n.subs[0]);
			return Rep(std::move(sub), n.min, n.max);
		}
	}
	return Seq({});
}

static void finishRuleDef(RuleTable &table, std::vector<R> *targetEntries, const std::string &ruleName, const std::vector<Token> &body) {
	PNode node;
	std::size_t pos = 0;
	if (!parseBody(body, node, pos)) {
		printMsg(LogType::Error, 7, MsgId::RuleBodyFail, ruleName);
		return;
	}
	R r = table.stage(ruleName, buildPattern(node));
	targetEntries->push_back(std::move(r));
}

class BraceContext : public Context {
	std::vector<R> entries;
public:
	BraceContext(std::vector<R> e) : entries(std::move(e)) {}
	const std::vector<R> &entryRules() const override {
		return entries;
	}
	bool onLineEnd(RuleTable &, const R &matched, const std::vector<Token> &, const Match &) override {
		return matched && matched->name == "closeBrace";
	}
};

class RuleBodyContext : public Context {
	std::string ruleName;
	std::vector<R> *targetEntries;
	std::vector<Token> body;
	std::vector<R> entries;
public:
	RuleBodyContext(std::string name, std::vector<R> *target, std::vector<Token> init)
		: ruleName(std::move(name)), targetEntries(target), body(std::move(init)) {
		entries = { g_ruleBodyLine };
	}
	const std::vector<R> &entryRules() const override {
		return entries;
	}
	bool onLineEnd(RuleTable &table, const R &, const std::vector<Token> &line, const Match &) override {
		bool hasSemi = !line.empty() && line.back().kind == TokenKind::Text && line.back().text == ";";
		std::size_t end = hasSemi ? line.size() - 1 : line.size();
		for (std::size_t i = 0; i < end; i++) body.push_back(line[i]);
		if (!hasSemi) return false;
		finishRuleDef(table, targetEntries, ruleName, body);
		return true;
	}
};

class TopContext : public Context {
	LineRunner &runner;
	std::vector<R> entries;
public:
	TopContext(LineRunner &runner, std::vector<R> e) : runner(runner), entries(std::move(e)) {}
	TopContext(const TopContext &) = delete;
	TopContext &operator=(const TopContext &) = delete;
	TopContext(TopContext &&) = delete;
	TopContext &operator=(TopContext &&) = delete;
	const std::vector<R> &entryRules() const override {
		return entries;
	}
	bool onLineEnd(RuleTable &table, const R &matched, const std::vector<Token> &line, const Match &) override {
		if (!matched) return false;
		if (matched->name == "funcHead") runner.push(std::make_unique<BraceContext>(g_funcBody));
		else if (matched->name == "classHead") runner.push(std::make_unique<BraceContext>(g_classBody));
		else if (matched->name == "ruleDefLine") {
			bool hasSemi = !line.empty() && line.back().kind == TokenKind::Text && line.back().text == ";";
			std::vector<Token> init;
			std::size_t end = hasSemi ? line.size() - 1 : line.size();
			for (std::size_t i = 3; i < end; i++) init.push_back(line[i]);
			if (hasSemi) finishRuleDef(table, &entries, line[1].text, init);
			else runner.push(std::make_unique<RuleBodyContext>(line[1].text, &entries, std::move(init)));
		}
		return false;
	}
};

export std::unique_ptr<Context> installCoreGrammar(RuleTable &table, LineRunner &runner) {
	P name = Class("name", isName);
	P str = Class("string", isStringTok);
	P num = Class("number", isNumber);
	P notSemi = Class("·Ç';'", isNotSemi);
	P type = Alt({ Tok("int"), Tok("void"), name });
	P param = Alt({ Seq({ Tok("const"), name, Tok("&") }), name });
	P params = Seq({ Opt(param), Rep(Seq({ Tok(","), param }), 0) });
	P arg = Alt({ str, name, num });
	P args = Seq({ Opt(arg), Rep(Seq({ Tok(","), arg }), 0) });

	auto r_include = table.define("includeLine", Seq({ Tok("#include"), str }));
	auto r_func = table.define("funcHead", Seq({ type, name, Tok("("), params, Tok(")"), Tok("{") }));
	auto r_call = table.define("callStmt", Seq({ name, Tok("."), name, Tok("("), args, Tok(")"), Tok(";") }));
	auto r_ret = table.define("retStmt", Seq({ Tok("return"), Alt({ str, name, num }), Tok(";") }));
	auto r_class = table.define("classHead", Seq({ Tok("class"), name, Tok("{") }));
	auto r_vis = table.define("visibility", Seq({ Alt({ Tok("public"), Tok("private") }), Tok(":") }));
	auto r_method = table.define("methodDecl", Seq({ type, name, Tok("("), params, Tok(")"), Tok(";") }));
	auto r_global = table.define("globalDecl", Seq({ name, name, Tok(";") }));
	auto r_close = table.define("closeBrace", Tok("}"));
	auto r_ruleDef = table.define("ruleDefLine", Seq({ Tok("rule"), name, Tok("="), Rep(notSemi, 0), Opt(Tok(";")) }));
	g_ruleBodyLine = table.define("ruleBodyLine", Seq({ Rep(notSemi, 0), Opt(Tok(";")) }));

	g_funcBody = { r_call, r_ret, r_close };
	g_classBody = { r_vis, r_method, r_close };

	return std::make_unique<TopContext>(runner, std::vector<R>{ r_include, r_func, r_class, r_global, r_ruleDef });
}