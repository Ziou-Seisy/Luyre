export module LogMsg;

import LogBook;
import <cstddef>;
import <cstdint>;
import <format>;
import <string>;
import <string_view>;
import <utility>;

export enum class Lang : std::uint8_t {
	zh_CN,
	en_US
};

export Lang _option__LogMsg_language = Lang::zh_CN;

export enum class MsgId : std::uint8_t {
	LexLoneBackslash,
	LexCrossLine,
	LexUnterminated,
	LexBadEscape,
	DumpText,
	DumpNewline,
	DumpString,
	ParseLineFailed,
	DescAny,
	DescEnd,
	DescUndefinedRule,
	ParseLineOk,
	RuleBodyFail
};

struct MsgDef {
	std::string_view zh;
	std::string_view en;
};

const MsgDef msgs[] = {
	{ "{0}:{1}:{2}: 字符串末尾有孤立的反斜杠。",{} },
	{ "{0}:{1}:{2}: 字符串不允许跨行。",{} },
	{ "{0}:{1}:{2}: 字符串未终止。",{} },
	{ "{0}:{1}:{2}: 未知的转义序列。",{} },
	{ "{0}:{1}:{2} Text `{3}`",{} },
	{ "{0}:{1}:{2} Newline",{} },
	{ "{0}:{1}:{2} String `{3}` 原文 `{4}`",{} },
	{ "{0}:{1}:{2}: 行解析失败，期望：{3}。",{} },
	{ "任意 token",{} },
	{ "行尾",{} },
	{ "规则 '{0}'（未定义）",{} },
	{ "{0}:{1}:{2}: 匹配规则 '{3}'",{} },
	{ "规则 '{0}' 的定义无效。",{} }
};

export std::string_view msgText(MsgId id) {
	const MsgDef &def = msgs[static_cast<std::size_t>(id)];
	if (_option__LogMsg_language == Lang::en_US && !def.en.empty()) return def.en;
	return def.zh;
}

export template <class... Ts>
std::string msg(MsgId id, Ts&&... args) {
	return std::vformat(msgText(id), std::make_format_args(args...));
}

export template <class... Ts>
void printMsg(LogType type, unsigned short code, MsgId id, Ts&&... args) {
	logBook.printMsg(type, code, msg(id, std::forward<Ts>(args)...));
}