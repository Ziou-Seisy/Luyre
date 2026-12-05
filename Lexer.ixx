export module Lexer;

import LogBook;
import LogMsg;
import Inputer;
import <cstddef>;
import <cstdint>;
import <memory>;
import <string>;
import <string_view>;
import <utility>;
import <vector>;

export enum class TokenKind : std::uint8_t {
	Text,
	Newline,
	String
};

export struct Token {
	TokenKind kind;
	std::string text;
	std::size_t source;
	std::size_t start, end;
	std::size_t line, col;
};

export struct Source {
	std::string name;
	std::string text;
};

export class CookHandler {
public:
	virtual ~CookHandler() = default;
	virtual bool tryCook(const std::vector<Source> &srcs, const std::vector<Token> &toks, std::size_t pos, Token &out) = 0;
};

class StringHandler : public CookHandler {
	static bool unescape(std::string_view s, std::string &out) {
		out.clear();
		out.reserve(s.size());
		for (std::size_t i = 0; i < s.size(); i++) {
			if (s[i] != '\\') {
				out += s[i];
				continue;
			}
			if (++i >= s.size()) return false;
			switch (s[i]) {
				case 'n': out += '\n'; break;
				case 't': out += '\t'; break;
				case 'r': out += '\r'; break;
				case 'f': out += '\f'; break;
				case '\\': out += '\\'; break;
				case '\"': out += '\"'; break;
				case '\'': out += '\''; break;
				default: return false;
			}
		}
		return true;
	}
public:
	bool tryCook(const std::vector<Source> &srcs, const std::vector<Token> &toks, std::size_t pos, Token &out) override {
		const Token &t = toks[pos];
		if (t.kind != TokenKind::Text || t.text.empty()) return false;
		char q = 0;
		if (t.text[0] == '\"') q = '\"';
		else if (t.text[0] == '\'') q = '\'';
		if (!q) return false;

		const std::string &src = srcs[t.source].text;
		std::size_t p = t.start + 1;
		while (p < src.size()) {
			char c = src[p];
			if (c == '\\') {
				if (p + 1 >= src.size()) {
					printMsg(LogType::Error, 4, MsgId::LexLoneBackslash, srcs[t.source].name, t.line, t.col);
					return false;
				}
				p += 2;
				continue;
			}
			if (c == q) break;
			if (c == '\n' || c == '\r' || c == '\f') {
				printMsg(LogType::Error, 4, MsgId::LexCrossLine, srcs[t.source].name, t.line, t.col);
				return false;
			}
			p++;
		}
		if (p >= src.size()) {
			printMsg(LogType::Error, 4, MsgId::LexUnterminated, srcs[t.source].name, t.line, t.col);
			return false;
		}

		std::string value;
		if (!unescape(std::string_view(src).substr(t.start + 1, p - t.start - 1), value)) {
			printMsg(LogType::Error, 4, MsgId::LexBadEscape, srcs[t.source].name, t.line, t.col);
			return false;
		}
		out = Token{ TokenKind::String, std::move(value), t.source, t.start, static_cast<std::size_t>(p + 1), t.line, t.col };
		return true;
	}
};

export class Lexer {
public:
	std::vector<Source> sources;
	std::vector<Token> tokens;
private:
	std::vector<std::unique_ptr<CookHandler>> handlers;
public:
	Lexer() {
		handlers.push_back(std::make_unique<StringHandler>());
	}
	void addHandler(std::unique_ptr<CookHandler> h) {
		handlers.push_back(std::move(h));
	}
	void tokenize(Inputer &in) {
		read(in);
		for (std::size_t s = 0; s < sources.size(); s++) scan(s);
	}
	void cook() {
		std::vector<Token> out;
		out.reserve(tokens.size());
		for (std::size_t i = 0; i < tokens.size();) {
			Token cooked;
			if (cookAt(i, cooked)) {
				std::size_t j = i + 1;
				while (j < tokens.size() && tokens[j].source == cooked.source && tokens[j].start < cooked.end) j++;
				out.push_back(std::move(cooked));
				i = j;
			}
			else {
				out.push_back(std::move(tokens[i]));
				i++;
			}
		}
		tokens = std::move(out);
	}
private:
	void read(Inputer &in) {
		const char *curName = nullptr;
		std::string buf;
		while (!in.isEnd()) {
			int c = in.getChar();
			if (c == -1) continue;
			const char *name = in.sourceName();
			if (name != curName) {
				if (curName) sources.push_back({ curName, std::move(buf) });
				curName = name;
				buf.clear();
			}
			buf += static_cast<char>(c);
		}
		if (curName) sources.push_back({ curName, std::move(buf) });
	}
	void scan(std::size_t s) {
		const std::string &text = sources[s].text;
		std::size_t line = 1, col = 1;
		std::size_t p = 0, tokStart = 0;
		std::size_t tokLine = 0, tokCol = 0;
		bool open = false;
		auto flush = [&]() {
			if (open) {
				tokens.push_back({ TokenKind::Text, text.substr(tokStart, p - tokStart), s, static_cast<std::size_t>(tokStart), static_cast<std::size_t>(p), tokLine, tokCol });
				open = false;
			}
		};
		while (p < text.size()) {
			char c = text[p];
			if (c == ' ' || c == '\t' || c == '\v') {
				flush();
				col = (c == '\t') ? (col - 1) / 8 * 8 + 9 : col + 1;
				p++;
			}
			else if (c == '\n' || c == '\r' || c == '\f') {
				flush();
				std::size_t nlLine = line, nlCol = col;
				std::size_t nlStart = p;
				if (c == '\r' && p + 1 < text.size() && text[p + 1] == '\n') p++;
				p++;
				line++;
				col = 1;
				tokens.push_back({ TokenKind::Newline, "", s, static_cast<std::size_t>(nlStart), static_cast<std::size_t>(p), nlLine, nlCol });
			}
			else {
				if (!open) {
					tokStart = p;
					tokLine = line;
					tokCol = col;
					open = true;
				}
				col++;
				p++;
			}
		}
		flush();
	}
	bool cookAt(std::size_t pos, Token &out) {
		for (auto &h : handlers)
			if (h->tryCook(sources, tokens, pos, out)) return true;
		return false;
	}
};