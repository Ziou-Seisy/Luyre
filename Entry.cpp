import LogBook;
import LogMsg;
import Argument;
import Inputer;
import FileInput;
import Lexer;
import Rule;
import CoreGrammar;

int main(int argc, char **argv) {
	CommandLineArgument argument{ argc, argv };
	if (auto r = argument.check()) return r;

	Inputer inputer;
	for (int i = argc - 1; i >= 2; i--) {
		inputer.push(Inputer::makeUnique<FileInputer>(argv[i]));
	}

	Lexer lexer;
	lexer.tokenize(inputer);
	lexer.cook();

	RuleTable table;
	LineRunner runner{ table };
	runner.push(installCoreGrammar(table, runner));
	runner.run(lexer.tokens, lexer.sources);

	return 0;
}