export module FileInput;
import Inputer;
import <fstream>;

export class FileInputer : public InputerOnce {
	const char* path;
	std::ifstream fin;
	bool needNl = true;
public:
	FileInputer(const char *path):path(path),fin(path){}
	inline bool isOpen() {
		return fin.is_open();
	}
	const char* sourceName() const override {
		return path;
	}
	virtual int getChar() override {
		if (!fin.is_open()) return -1;
		if (fin.eof()) {
			if (needNl) {
				needNl = false;
				return '\n';
			}
			return -1;
		}
		int c = fin.get();
		if (c == EOF) {
			if (needNl) {
				needNl = false;
				return '\n';
			}
			return -1;
		}
		needNl = !(c == '\n' || c == '\r' || c == '\f');
		return c;
	}
	virtual bool isEnd() override {
		if (!fin.is_open()) return true;
		return fin.eof();
	}
public:
	FileInputer(FileInputer &&other) = delete;
	FileInputer &operator=(FileInputer &&other) = delete;
	FileInputer(const FileInputer &other) = delete;
	FileInputer &operator=(const FileInputer &other) = delete;
};