export module Rule;

import Lexer;
import LogMsg;
import <cstddef>;
import <memory>;
import <string>;
import <string_view>;
import <unordered_map>;
import <utility>;
import <vector>;

export struct Pattern {
	enum class Kind : std::uint8_t {
		Tok, Any, Class, End, Seq, Alt, Rep, Ref
	};
	Kind kind = Kind::Tok;
	std::string text;
	bool (*pred)(const Token &) = nullptr;
	std::vector<std::shared_ptr<Pattern>> subs;
	std::size_t min = 0;
	std::size_t max = std::string::npos;
};

export std::shared_ptr<Pattern> Tok(std::string text) {
	auto p = std::make_shared<Pattern>();
	p->kind = Pattern::Kind::Tok;
	p->text = std::move(text);
	return p;
}

export std::shared_ptr<Pattern> Any() {
	auto p = std::make_shared<Pattern>();
	p->kind = Pattern::Kind::Any;
	return p;
}

export std::shared_ptr<Pattern> Class(std::string desc, bool (*pred)(const Token &)) {
	auto p = std::make_shared<Pattern>();
	p->kind = Pattern::Kind::Class;
	p->text = std::move(desc);
	p->pred = pred;
	return p;
}

export std::shared_ptr<Pattern> End() {
	auto p = std::make_shared<Pattern>();
	p->kind = Pattern::Kind::End;
	return p;
}

export std::shared_ptr<Pattern> Seq(std::vector<std::shared_ptr<Pattern>> subs) {
	auto p = std::make_shared<Pattern>();
	p->kind = Pattern::Kind::Seq;
	p->subs = std::move(subs);
	return p;
}

export std::shared_ptr<Pattern> Alt(std::vector<std::shared_ptr<Pattern>> subs) {
	auto p = std::make_shared<Pattern>();
	p->kind = Pattern::Kind::Alt;
	p->subs = std::move(subs);
	return p;
}

export std::shared_ptr<Pattern> Rep(std::shared_ptr<Pattern> sub, std::size_t min, std::size_t max = std::string::npos) {
	auto p = std::make_shared<Pattern>();
	p->kind = Pattern::Kind::Rep;
	p->subs.push_back(std::move(sub));
	p->min = min;
	p->max = max;
	return p;
}

export std::shared_ptr<Pattern> Opt(std::shared_ptr<Pattern> sub) {
	return Rep(std::move(sub), 0, 1);
}

export std::shared_ptr<Pattern> Ref(std::string name) {
	auto p = std::make_shared<Pattern>();
	p->kind = Pattern::Kind::Ref;
	p->text = std::move(name);
	return p;
}

export class Rule {
public:
	std::string name;
	std::shared_ptr<Pattern> pattern;
};

export class RuleTable {
	std::unordered_map<std::string, std::shared_ptr<Rule>> rules;
	std::unordered_map<std::string, std::shared_ptr<Rule>> staged;
public:
	std::shared_ptr<Rule> define(std::string name, std::shared_ptr<Pattern> p) {
		auto r = std::make_shared<Rule>();
		r->name = name;
		r->pattern = std::move(p);
		rules[std::move(name)] = r;
		return r;
	}
	std::shared_ptr<Rule> stage(std::string name, std::shared_ptr<Pattern> p) {
		auto r = std::make_shared<Rule>();
		r->name = name;
		r->pattern = std::move(p);
		staged[std::move(name)] = r;
		return r;
	}
	void commit() {
		for (auto &kv : staged) rules[kv.first] = std::move(kv.second);
		staged.clear();
	}
	const Rule *find(const std::string &name) const {
		auto it = rules.find(name);
		return it == rules.end() ? nullptr : it->second.get();
	}
};

export struct Match {
	bool ok = false;
	std::size_t end = 0;
	std::size_t failPos = 0;
	std::vector<std::string> expected;
};

static void mergeFail(Match &out, const Match &m) {
	if (m.failPos > out.failPos || (m.failPos == out.failPos && out.expected.empty())) {
		out.failPos = m.failPos;
		out.expected = m.expected;
	}
	else if (m.failPos == out.failPos) {
		out.expected.insert(out.expected.end(), m.expected.begin(), m.expected.end());
	}
}

static void failAt(Match &out, std::size_t pos, std::string what) {
	if (pos > out.failPos || (pos == out.failPos && out.expected.empty())) {
		out.failPos = pos;
		out.expected = { std::move(what) };
	}
	else if (pos == out.failPos) {
		out.expected.push_back(std::move(what));
	}
}

static bool matchSeq(const Pattern &p, const std::vector<Token> &line, std::size_t idx, std::size_t pos, const RuleTable &table, Match &out);
static bool matchRep(const Pattern &p, const std::vector<Token> &line, std::size_t pos, const RuleTable &table, Match &out, const Pattern *seqParent, std::size_t seqIdx);

static bool matchImpl(const Pattern &p, const std::vector<Token> &line, std::size_t pos, const RuleTable &table, Match &out) {
	switch (p.kind) {
		case Pattern::Kind::Tok:
			if (pos < line.size() && line[pos].text == p.text) {
				out.end = pos + 1;
				return true;
			}
			failAt(out, pos, "'" + p.text + "'");
			return false;
		case Pattern::Kind::Any:
			if (pos < line.size()) {
				out.end = pos + 1;
				return true;
			}
			failAt(out, pos, msg(MsgId::DescAny));
			return false;
		case Pattern::Kind::End:
			if (pos == line.size()) {
				out.end = pos;
				return true;
			}
			failAt(out, pos, msg(MsgId::DescEnd));
			return false;
		case Pattern::Kind::Class:
			if (pos < line.size() && p.pred(line[pos])) {
				out.end = pos + 1;
				return true;
			}
			failAt(out, pos, p.text);
			return false;
		case Pattern::Kind::Ref:
		{
			const Rule *r = table.find(p.text);
			if (!r) {
				failAt(out, pos, msg(MsgId::DescUndefinedRule, p.text));
				return false;
			}
			return matchImpl(*r->pattern, line, pos, table, out);
		}
		case Pattern::Kind::Seq:
			return matchSeq(p, line, 0, pos, table, out);
		case Pattern::Kind::Alt:
		{
			Match best;
			for (const auto &s : p.subs) {
				Match m;
				if (matchImpl(*s, line, pos, table, m)) {
					out = std::move(m);
					return true;
				}
				mergeFail(best, m);
			}
			out = std::move(best);
			return false;
		}
		case Pattern::Kind::Rep:
			return matchRep(p, line, pos, table, out, nullptr, 0);
	}
	return false;
}

static bool matchSeq(const Pattern &p, const std::vector<Token> &line, std::size_t idx, std::size_t pos, const RuleTable &table, Match &out) {
	if (idx >= p.subs.size()) {
		out.end = pos;
		return true;
	}
	const Pattern &sub = *p.subs[idx];
	if (sub.kind == Pattern::Kind::Rep)
		return matchRep(sub, line, pos, table, out, &p, idx);
	Match m;
	if (!matchImpl(sub, line, pos, table, m)) {
		mergeFail(out, m);
		return false;
	}
	return matchSeq(p, line, idx + 1, m.end, table, out);
}

static bool matchRep(const Pattern &p, const std::vector<Token> &line, std::size_t pos, const RuleTable &table, Match &out, const Pattern *seqParent, std::size_t seqIdx) {
	if (p.subs.empty()) {
		failAt(out, pos, "Rep()");
		return false;
	}
	std::vector<std::size_t> ends{ pos };
	Match lastFail;
	while (ends.size() - 1 < p.max) {
		Match m;
		if (!matchImpl(*p.subs[0], line, ends.back(), table, m)) {
			lastFail = std::move(m);
			break;
		}
		if (m.end == ends.back()) break;
		ends.push_back(m.end);
	}
	std::size_t cnt = ends.size() - 1;
	if (cnt < p.min) {
		out = std::move(lastFail);
		return false;
	}
	if (!seqParent) {
		out.end = ends.back();
		return true;
	}
	for (std::size_t c = cnt + 1; c-- > 0;) {
		if (c < p.min) break;
		Match rest;
		if (matchSeq(*seqParent, line, seqIdx + 1, ends[c], table, rest)) {
			out = std::move(rest);
			return true;
		}
		mergeFail(out, rest);
	}
	return false;
}

export bool match(const Pattern &p, const std::vector<Token> &line, std::size_t pos, const RuleTable &table, Match &out) {
	Match m;
	bool ok = matchImpl(p, line, pos, table, m);
	m.ok = ok;
	out = std::move(m);
	return ok;
}

export class Context {
public:
	virtual ~Context() = default;
	virtual const std::vector<std::shared_ptr<Rule>> &entryRules() const = 0;
	virtual bool onLineEnd(RuleTable &table, const std::shared_ptr<Rule> &matched, const std::vector<Token> &line, const Match &m) = 0;
};

export class LineRunner {
	RuleTable &table;
	std::vector<std::unique_ptr<Context>> ctxStack;
	static std::string joinExpected(const Match &m) {
		std::string s;
		for (std::size_t i = 0; i < m.expected.size(); i++) {
			if (i) s += "¡¢";
			s += m.expected[i];
		}
		return s;
	}
public:
	LineRunner(RuleTable &table) : table(table) {}
	void push(std::unique_ptr<Context> c) {
		ctxStack.push_back(std::move(c));
	}
	void run(const std::vector<Token> &tokens, const std::vector<Source> &sources) {
		if (ctxStack.empty()) return;
		std::size_t i = 0;
		while (i < tokens.size()) {
			std::vector<Token> line;
			while (i < tokens.size() && tokens[i].kind != TokenKind::Newline) {
				line.push_back(tokens[i]);
				i++;
			}
			if (i < tokens.size()) i++;

			Match best;
			std::shared_ptr<Rule> matched;
			for (const auto &r : ctxStack.back()->entryRules()) {
				Match m;
				if (match(*r->pattern, line, 0, table, m)) {
					if (m.end == line.size()) {
						matched = r;
						best = std::move(m);
						break;
					}
					Match rest;
					failAt(rest, m.end, msg(MsgId::DescEnd));
					mergeFail(best, rest);
					continue;
				}
				mergeFail(best, m);
			}
			if (matched && !line.empty()) {
				const Token &t = line[0];
				printMsg(LogType::Trace, 6, MsgId::ParseLineOk, sources[t.source].name, t.line, t.col, matched->name);
			}
			else if (!line.empty()) {
				const Token &t = line[0];
				printMsg(LogType::Error, 5, MsgId::ParseLineFailed, sources[t.source].name, t.line, t.col, joinExpected(best));
			}

			bool pop = ctxStack.back()->onLineEnd(table, matched, line, best);
			if (pop && ctxStack.size() > 1) ctxStack.pop_back();
			table.commit();
		}
	}
public:
	LineRunner(const LineRunner &) = delete;
	LineRunner &operator=(const LineRunner &) = delete;
	LineRunner(LineRunner &&) = delete;
	LineRunner &operator=(LineRunner &&) = delete;
};