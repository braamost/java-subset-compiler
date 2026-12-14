#include "../first_follow.hpp"
#include "../grammar_reader.hpp"
#include "../parse_table.hpp"
#include "../parser.hpp"
#include "../../lexer/lexer.hpp"

#include <fstream>
#include <iostream>
#include <iterator>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

void require(bool condition, const std::string& message) {
    if (!condition) throw std::runtime_error(message);
}

std::string read_file(const std::string& path) {
    std::ifstream input(path, std::ios::binary);
    if (!input) throw std::runtime_error("cannot open test file: " + path);
    return std::string(std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>());
}

std::string join(const std::vector<std::string>& values) {
    std::ostringstream output;
    for (std::size_t index = 0; index < values.size(); ++index) {
        if (index != 0) output << ' ';
        output << values[index];
    }
    return output.str();
}

ParseResult parse_source(const LexerDefinition& language, const Grammar& grammar,
                         const FirstFollowSets& sets, const ParseTable& table,
                         const std::string& source) {
    std::istringstream source_input(source);
    Scanner scanner = language.scanner(source_input);
    return Parser(grammar, sets, table, scanner).parse();
}

std::vector<std::string> scan_types(const LexerDefinition& language, const std::string& source) {
    std::istringstream source_input(source);
    Scanner scanner = language.scanner(source_input);
    std::vector<std::string> types;
    while (auto token = scanner.nextToken()) types.push_back(token->type);
    return types;
}

void test_valid_java_subset(const LexerDefinition& language, const Grammar& grammar,
                            const FirstFollowSets& sets, const ParseTable& table) {
    const std::string source = read_file("src/parser/test_files/java_subset.java");
    const ParseResult result = parse_source(language, grammar, sets, table, source);
    require(result.accepted, "valid Java-subset sample was rejected");
    require(result.errors.empty(), "valid Java-subset sample produced diagnostics");
    require(!result.derivation.empty() && result.derivation.front() == grammar.start_symbol,
            "derivation does not begin with the grammar start symbol");

    const std::vector<std::string> types = scan_types(language, source);
    require(result.derivation.back() == join(types),
            "final derivation form does not match the scanner token stream");
}

void test_phase1_sample(const LexerDefinition& language, const Grammar& grammar,
                        const FirstFollowSets& sets, const ParseTable& table) {
    const std::string source = read_file("src/lexer/test_files/phase1_program.java");
    const ParseResult result = parse_source(language, grammar, sets, table, source);
    require(result.accepted, "Phase 1 sample program was rejected");
    require(result.errors.empty(), "Phase 1 sample program produced diagnostics");

    const std::vector<std::string> types = scan_types(language, source);
    require(!result.derivation.empty() && result.derivation.back() == join(types),
            "Phase 1 sample derivation does not match its token stream");
}

void test_recovery_and_resume(const LexerDefinition& language, const Grammar& grammar,
                              const FirstFollowSets& sets, const ParseTable& table) {
    const std::string source = "x = ; while (x > 0) { x = x - 1; }";
    const ParseResult result = parse_source(language, grammar, sets, table, source);
    require(!result.accepted, "input with a missing expression was accepted");
    require(!result.errors.empty(), "syntax error was not reported");
    for (const std::string& error : result.errors)
        require(error.rfind("Parse Error: ", 0) == 0,
                "parser syntax error is missing the Parse Error prefix");
    bool resumed_at_while = false;
    for (const std::string& form : result.derivation) {
        if (form.find("while") != std::string::npos) resumed_at_while = true;
    }
    require(resumed_at_while, "parser did not resume at the valid while statement");
}

void test_trailing_input(const LexerDefinition& language, const Grammar& grammar,
                         const FirstFollowSets& sets, const ParseTable& table) {
    const ParseResult result = parse_source(language, grammar, sets, table,
                                            "class Sample {} int extra;");
    require(!result.accepted, "input with trailing tokens was accepted");
    require(result.errors.size() == 3, "not every trailing token was reported");
    for (const std::string& error : result.errors)
        require(error.rfind("Parse Error: Unexpected token: ", 0) == 0,
                "trailing-token error has an inconsistent format");
}

void test_unexpected_eof(const LexerDefinition& language, const Grammar& grammar,
                         const FirstFollowSets& sets, const ParseTable& table) {
    const ParseResult result = parse_source(language, grammar, sets, table, "int value");
    require(!result.accepted, "input missing its semicolon was accepted at EOF");
    require(!result.errors.empty(), "unexpected EOF was not reported");
    for (const std::string& error : result.errors)
        require(error.rfind("Parse Error: ", 0) == 0,
                "unexpected-EOF error is missing the Parse Error prefix");
}

void test_lexical_error_is_reported(const LexerDefinition& language, const Grammar& grammar,
                                    const FirstFollowSets& sets, const ParseTable& table) {
    const ParseResult result = parse_source(language, grammar, sets, table, "int @ value;");
    require(!result.accepted, "input containing a lexical error was accepted");
    bool reported = false;
    for (const std::string& error : result.errors) {
        if (error == "Unrecognized character '@'")
            reported = true;
    }
    require(reported, "parser result omitted the invalid character or its source position");
}

void test_non_ll1_grammar() {
    std::istringstream grammar_input(
        "S ::= 'id' | 'id' 'assign' 'id'\n");
    const Grammar grammar = GrammarReader{}.read(grammar_input);
    const FirstFollowSets sets = FirstFollowCalculator{}.compute(grammar);
    const ParseTable table = ParseTableBuilder{}.build(grammar, sets);
    bool found_conflict = false;
    for (const auto& cell : table) {
        if (cell.second.size() > 1) found_conflict = true;
    }
    require(found_conflict, "non-LL(1) grammar did not produce a table conflict");
}

int main() {
    try {
        std::ifstream rules_input("src/lexer/test_files/phase1.rules");
        if (!rules_input) throw std::runtime_error("cannot open Phase 1 rules file");
        LexerDefinition language(rules_input);

        std::ifstream grammar_input("src/parser/test_files/java_subset.grammar");
        if (!grammar_input) throw std::runtime_error("cannot open Java-subset grammar file");
        const Grammar grammar = GrammarReader{}.read(grammar_input);
        const FirstFollowSets sets = FirstFollowCalculator{}.compute(grammar);
        const ParseTable table = ParseTableBuilder{}.build(grammar, sets);
        for (const auto& cell : table) {
            require(cell.second.size() <= 1,
                    "Java-subset grammar is not LL(1) at " + cell.first.first +
                        " with lookahead " + cell.first.second);
        }

        test_valid_java_subset(language, grammar, sets, table);
        test_phase1_sample(language, grammar, sets, table);
        test_recovery_and_resume(language, grammar, sets, table);
        test_trailing_input(language, grammar, sets, table);
        test_unexpected_eof(language, grammar, sets, table);
        test_lexical_error_is_reported(language, grammar, sets, table);
        test_non_ll1_grammar();

        std::cout << "PASS: parser end-to-end checks\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "FAIL: " << error.what() << '\n';
        return 1;
    }
}
