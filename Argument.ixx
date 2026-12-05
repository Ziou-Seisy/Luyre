export module Argument;

import LogBook;

export class CommandLineArgument {
	int argc, _;
	char **argv;
public:
	CommandLineArgument(int argc, char **argv):argc(argc),argv(argv){}
	int check() {
		if (argc <= 0) {
			logBook.printMsg(LogType::Error, 1, "Command line argument missing.");
			return 10;
		}
		logBook.printMsg(LogType::Trace, 1, logBook.format("Name at program startup : `{}`.", argv[0]));
		if (argc <= 1) {
			logBook.printMsg(LogType::Error, 2, "Command line argument insufficient: No output files provided.");
			return 10;
		}
		logBook.printMsg(LogType::Trace, 2, logBook.format("Output file : `{}`.", argv[1]));
		if (argc <= 2) {
			logBook.printMsg(LogType::Error, 3, "Command line argument insufficient: No input files provided.");
			return 10;
		}

		for (int i = 2; i < argc; i++) {
			logBook.printMsg(LogType::Trace, 3, logBook.format("Input file : `{}`.", argv[i]));
		}

		return 0;
	}
};