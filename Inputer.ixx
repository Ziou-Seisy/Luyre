export module Inputer;
import <stack>;
import <memory>;
import <string>;

export class InputerOnce {
public:
	virtual ~InputerOnce() = default;
	virtual int getChar() {
		return -1;
	}
	virtual bool isEnd() {
		return 1;
	}
	virtual const char* sourceName() const {
		return "";
	}
};

export class Inputer {
	std::stack<std::unique_ptr<InputerOnce>> objStack;
public:
	void push(std::unique_ptr<InputerOnce> obj) {
		objStack.push(std::move(obj));
	}
	bool empty() const {
		return objStack.empty();
	}
	void pop() {
		objStack.pop();
	}
	template<typename T, typename... Args> static std::unique_ptr<T> makeUnique(Args&&... args) {
		return std::make_unique<T>(std::forward<Args>(args)...);
	}
public:
	int getChar() {
		while (!objStack.empty()) {
			if (objStack.top()->isEnd())objStack.pop();
			else break;
		}
		if (objStack.empty()) return -1;
		return objStack.top()->getChar();
	}
	bool isEnd() const {
		return objStack.empty();
	}
	const char* sourceName() const {
		return objStack.empty() ? "" : objStack.top()->sourceName();
	}
};