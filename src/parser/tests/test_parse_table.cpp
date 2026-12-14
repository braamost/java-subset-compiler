#include "../parse_table.hpp"

#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>

#define CHECK(cond)                                                                          \
    do {                                                                                     \
        if (!(cond)) {                                                                       \
            std::cerr << "FAIL (" << __FILE__ << ":" << __LINE__ << "): " #cond << '\n';     \
            std::exit(1);                                                                    \
        }                                                                                    \
    } while (false)

namespace {

GrammarSymbol T(const std::string& name) {
    return GrammarSymbol{SymbolKind::terminal, name};
}

GrammarSymbol NT(const std::string& name) {
    return GrammarSymbol{SymbolKind::nonterminal, name};
}

bool hasConflict(const ParseTable& table) {
    for (const auto& cell : table) {
        if (cell.second.size() > 1) {
            return true;
        }
    }
    return false;
}

// Test 1: Classic LL(1) expression grammar with epsilon productions and '$'
void testExpressionGrammar() {
    Grammar g;
    g.start_symbol = "E";
    g.nonterminals = {"E", "E_PRIME", "T", "T_PRIME", "F"};
    g.terminals = {"addop", "mulop", "(", ")", "id"};
    g.productions = {
        {0, "E", {NT("T"), NT("E_PRIME")}},
        {1, "E_PRIME", {T("addop"), NT("T"), NT("E_PRIME")}},
        {2, "E_PRIME", {}}, // \L
        {3, "T", {NT("F"), NT("T_PRIME")}},
        {4, "T_PRIME", {T("mulop"), NT("F"), NT("T_PRIME")}},
        {5, "T_PRIME", {}}, // \L
        {6, "F", {T("("), NT("E"), T(")")}},
        {7, "F", {T("id")}}
    };

    FirstFollowSets sets;
    sets.first = {
        {"E", {"(", "id"}},
        {"E_PRIME", {"addop", kEpsilon}},
        {"T", {"(", "id"}},
        {"T_PRIME", {"mulop", kEpsilon}},
        {"F", {"(", "id"}}
    };
    sets.follow = {
        {"E", {")", kEndOfInput}},
        {"E_PRIME", {")", kEndOfInput}},
        {"T", {"addop", ")", kEndOfInput}},
        {"T_PRIME", {"addop", ")", kEndOfInput}},
        {"F", {"mulop", "addop", ")", kEndOfInput}}
    };

    const ParseTable table = ParseTableBuilder{}.build(g, sets);

    CHECK(!hasConflict(table));
    CHECK((table.at({"E", "id"}) == std::vector<std::size_t>{0}));
    CHECK((table.at({"E", "("}) == std::vector<std::size_t>{0}));
    CHECK((table.at({"E_PRIME", "addop"}) == std::vector<std::size_t>{1}));
    CHECK((table.at({"E_PRIME", ")"}) == std::vector<std::size_t>{2}));
    CHECK((table.at({"E_PRIME", kEndOfInput}) == std::vector<std::size_t>{2}));
    CHECK((table.at({"T_PRIME", "mulop"}) == std::vector<std::size_t>{4}));
    CHECK((table.at({"T_PRIME", "addop"}) == std::vector<std::size_t>{5}));
    CHECK((table.at({"T_PRIME", ")"}) == std::vector<std::size_t>{5}));
    CHECK((table.at({"T_PRIME", kEndOfInput}) == std::vector<std::size_t>{5}));
    CHECK((table.at({"F", "("}) == std::vector<std::size_t>{6}));
    CHECK((table.at({"F", "id"}) == std::vector<std::size_t>{7}));

    // Error cells must be omitted from the table
    CHECK(table.count({"E", "addop"}) == 0);
    CHECK(table.count({"F", kEndOfInput}) == 0);
}

// Test 2: Multi-symbol nullable RHS (S -> A B where both A and B derive \L)
void testNullableSequence() {
    Grammar g;
    g.start_symbol = "S";
    g.nonterminals = {"S", "A", "B"};
    g.terminals = {"a", "b"};
    g.productions = {
        {0, "S", {NT("A"), NT("B")}},
        {1, "A", {T("a")}},
        {2, "A", {}},
        {3, "B", {T("b")}},
        {4, "B", {}}
    };

    FirstFollowSets sets;
    sets.first = {
        {"S", {"a", "b", kEpsilon}},
        {"A", {"a", kEpsilon}},
        {"B", {"b", kEpsilon}}
    };
    sets.follow = {
        {"S", {kEndOfInput}},
        {"A", {"b", kEndOfInput}},
        {"B", {kEndOfInput}}
    };

    const ParseTable table = ParseTableBuilder{}.build(g, sets);

    CHECK(!hasConflict(table));
    CHECK((table.at({"S", "a"}) == std::vector<std::size_t>{0}));
    CHECK((table.at({"S", "b"}) == std::vector<std::size_t>{0}));
    CHECK((table.at({"S", kEndOfInput}) == std::vector<std::size_t>{0}));
    CHECK((table.at({"A", "a"}) == std::vector<std::size_t>{1}));
    CHECK((table.at({"A", "b"}) == std::vector<std::size_t>{2}));
    CHECK((table.at({"A", kEndOfInput}) == std::vector<std::size_t>{2}));
}

// Test 3: Java-subset right-factored rules (MODIFIER, CLASS_MEMBER_BODY, MEMBER_TAIL)
void testJavaSubsetSlice() {
    Grammar g;
    g.start_symbol = "CLASS_MEMBER";
    g.nonterminals = {"CLASS_MEMBER", "MODIFIER", "CLASS_MEMBER_BODY", "MEMBER_TAIL", "PRIMITIVE_TYPE"};
    g.terminals = {"public", "private", "protected", "int", "float", "id", "assign", ";", "(", ")"};
    g.productions = {
        {0, "CLASS_MEMBER", {NT("MODIFIER"), NT("CLASS_MEMBER_BODY")}},
        {1, "MODIFIER", {T("public")}},
        {2, "MODIFIER", {T("private")}},
        {3, "MODIFIER", {T("protected")}},
        {4, "MODIFIER", {}}, // \L
        {5, "CLASS_MEMBER_BODY", {NT("PRIMITIVE_TYPE"), T("id"), NT("MEMBER_TAIL")}},
        {6, "CLASS_MEMBER_BODY", {T("id"), T("assign"), T("id"), T(";")}},
        {7, "MEMBER_TAIL", {T(";")}},
        {8, "MEMBER_TAIL", {T("("), T(")")}},
        {9, "PRIMITIVE_TYPE", {T("int")}},
        {10, "PRIMITIVE_TYPE", {T("float")}}
    };

    FirstFollowSets sets;
    sets.first = {
        {"CLASS_MEMBER", {"public", "private", "protected", "int", "float", "id"}},
        {"MODIFIER", {"public", "private", "protected", kEpsilon}},
        {"CLASS_MEMBER_BODY", {"int", "float", "id"}},
        {"MEMBER_TAIL", {";", "("}},
        {"PRIMITIVE_TYPE", {"int", "float"}}
    };
    sets.follow = {
        {"CLASS_MEMBER", {kEndOfInput}},
        {"MODIFIER", {"int", "float", "id"}},
        {"CLASS_MEMBER_BODY", {kEndOfInput}},
        {"MEMBER_TAIL", {kEndOfInput}},
        {"PRIMITIVE_TYPE", {"id"}}
    };

    const ParseTable table = ParseTableBuilder{}.build(g, sets);

    CHECK(!hasConflict(table));
    // When modifier is omitted, lookahead 'int', 'float', or 'id' chooses MODIFIER -> \L (id 4)
    CHECK((table.at({"MODIFIER", "int"}) == std::vector<std::size_t>{4}));
    CHECK((table.at({"MODIFIER", "float"}) == std::vector<std::size_t>{4}));
    CHECK((table.at({"MODIFIER", "id"}) == std::vector<std::size_t>{4}));
    CHECK((table.at({"MODIFIER", "public"}) == std::vector<std::size_t>{1}));
    CHECK((table.at({"MEMBER_TAIL", ";"}) == std::vector<std::size_t>{7}));
    CHECK((table.at({"MEMBER_TAIL", "("}) == std::vector<std::size_t>{8}));
}

// Test 4: FIRST/FIRST conflict detection (common prefix)
void testFirstFirstConflict() {
    Grammar g;
    g.start_symbol = "S";
    g.nonterminals = {"S"};
    g.terminals = {"if", "else", "id"};
    g.productions = {
        {0, "S", {T("if"), T("id")}},
        {1, "S", {T("if"), T("id"), T("else"), T("id")}}
    };

    FirstFollowSets sets;
    sets.first = {{"S", {"if"}}};
    sets.follow = {{"S", {kEndOfInput}}};

    const ParseTable table = ParseTableBuilder{}.build(g, sets);

    CHECK(hasConflict(table));
    CHECK((table.at({"S", "if"}) == std::vector<std::size_t>{0, 1}));
}

// Test 5: FIRST/FOLLOW conflict detection (nullable nonterminal ambiguity)
void testFirstFollowConflict() {
    Grammar g;
    g.start_symbol = "S";
    g.nonterminals = {"S", "A"};
    g.terminals = {"a"};
    g.productions = {
        {0, "S", {NT("A"), T("a")}},
        {1, "A", {T("a")}},
        {2, "A", {}}
    };

    FirstFollowSets sets;
    sets.first = {
        {"S", {"a"}},
        {"A", {"a", kEpsilon}}
    };
    sets.follow = {
        {"S", {kEndOfInput}},
        {"A", {"a"}}
    };

    const ParseTable table = ParseTableBuilder{}.build(g, sets);

    CHECK(hasConflict(table));
    CHECK((table.at({"A", "a"}) == std::vector<std::size_t>{1, 2}));
}

} // namespace

int main() {
    testExpressionGrammar();
    testNullableSequence();
    testJavaSubsetSlice();
    testFirstFirstConflict();
    testFirstFollowConflict();
    std::cout << "PASS: all ParseTableBuilder unit tests passed\n";
    return 0;
}