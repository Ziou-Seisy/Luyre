export module LogBook;

import <format>;
import <iostream>;
import <string>;

class LogCore {
protected:
	std::ostream &os;
public:
	using Text = const std::string &;
	LogCore & print(Text msg) {
		os << msg;
		return *this;
	}
	LogCore & endl() {
		os << std::endl;
		return *this;
	}
	LogCore(std::ostream & os):os(os){}
	LogCore(const LogCore &) = delete;
	LogCore &operator=(const LogCore &) = delete;
};

export enum class LogType : char {
	Trace = 0,
	Debug = 1,
	Info = 2,
	Warn = 3,
	Error = 4,
	Fatal = 5
};

export bool _option__LogBook_useColor = 1;

class LogBook : public LogCore {
public:
	LogBook(std::ostream &os) :LogCore(os) {}
	LogBook(const LogBook &) = delete;
	LogBook &operator=(const LogBook &) = delete;
public:
	using MsgCode = unsigned short;
	static char getTypeChar(LogType type) {
		switch (type) {
			case LogType::Trace:	return 'T';
			case LogType::Debug:	return 'D';
			case LogType::Info:	return 'I';
			case LogType::Warn:	return 'W';
			case LogType::Error:	return 'E';
			case LogType::Fatal:	return 'F';
			default: break;
		}
		return 'O';
	}
	static std::string getTypeColor(LogType type) {
		switch (type) {
			case LogType::Trace:	return "\033[92m";
			case LogType::Debug:	return "\033[36m";
			case LogType::Info:	return "\033[96m";
			case LogType::Warn:	return "\033[33m";
			case LogType::Error:	return "\033[31m";
			case LogType::Fatal:	return "\033[91m";
			default: break;
		}
		return "\033[90m";
	}
	static std::string getTypeColor() {
		return "\033[0m";
	}
	bool printNeed(LogType) {
		return 1;
	}
	void printMsg(LogType type, MsgCode id, Text text) {
		if (!printNeed(type))return;
		if (_option__LogBook_useColor) os << getTypeColor(type);
		os << std::format("[{}{:04}] ", getTypeChar(type), static_cast<unsigned short>(id));
		if (_option__LogBook_useColor) os << getTypeColor();
		os << text << std::endl;
	}
	void printMsg(MsgCode id, Text text) {
		printMsg((LogType)(id / 10000), MsgCode(id % 10000), text);
	}
	template <class... _Types> static std::string format(const std::format_string<_Types...> _Fmt, _Types&&... _Args) {
		return  std::vformat(_Fmt.get(),  std::make_format_args(_Args...));
	}
};

export LogBook logBook{ std::cout };