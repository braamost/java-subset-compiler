#include "../grammar_transformer.hpp"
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

bool hasLeftRecursion(const Grammar& g) {
    for (const Production& p : g.productions) {
        if (!p.right.empty() &&
            p.right.front().kind == SymbolKind::nonterminal &&
            p.right.front().name == p.left) {
            return true;
        }
    }
    return false;
}

bool hasCommonPrefix(const Grammar& g) {
    for (std::size_t i = 0; i < g.productions.size(); ++i) {
        for (std::size_t j = i + 1; j < g.productions.size(); ++j) {
            if (g.productions[i].left != g.productions[j].left) {
                continue;
            }
            if (!g.productions[i].right.empty() &&
                !g.productions[j].right.empty() &&
                g.productions[i].right.front().kind == g.productions[j].right.front().kind &&
                g.productions[i].right.front().name == g.productions[j].right.front().name) {
                return true;
            }
        }
    }
    return false;
}

bool hasTableConflict(const ParseTable& table) {
    for (const auto& cell : table) {
        if (cell.second.size() > 1) {
            return true;
        }
    }
    return false;
}

// Test 1: Direct left recursion (Phase 2.pdf expression grammar)
void testDirectLeftRecursion() {
    Grammar g;
    g.start_symbol = "E";
    g.nonterminals = {"E", "T", "F"};
    g.terminals = {"addop", "mulop", "(", ")", "id", "num"};
    g.productions = {
        {0, "E", {NT("E"), T("addop"), NT("T")}},
        {1, "E", {NT("T")}},
        {2, "T", {NT("T"), T("mulop"), NT("F")}},
        {3, "T", {NT("F")}},
        {4, "F", {T("("), NT("E"), T(")")}},
        {5, "F", {T("id")}},
        {6, "F", {T("num")}}
    };

    const Grammar out = GrammarTransformer{}.transform(g);

    CHECK(!hasLeftRecursion(out));
    CHECK(!hasCommonPrefix(out));
    CHECK(out.start_symbol == "E");
    CHECK(out.nonterminals.size() == 5); // E, E_PRIME, T, T_PRIME, F
    for (std::size_t i = 0; i < out.productions.size(); ++i) {
        CHECK(out.productions[i].id == i);
    }
}

// Test 2: Indirect left recursion (S -> A 'a' | 'b', A -> A 'c' | S 'd' | \L)
void testIndirectLeftRecursion() {
    Grammar g;
    g.start_symbol = "S";
    g.nonterminals = {"S", "A"};
    g.terminals = {"a", "b", "c", "d"};
    g.productions = {
        {0, "S", {NT("A"), T("a")}},
        {1, "S", {T("b")}},
        {2, "A", {NT("A"), T("c")}},
        {3, "A", {NT("S"), T("d")}},
        {4, "A", {}}
    };

    const Grammar out = GrammarTransformer{}.transform(g);

    CHECK(!hasLeftRecursion(out));
    CHECK(out.nonterminals.size() == 3); // S, A, A_PRIME
    for (std::size_t i = 0; i < out.productions.size(); ++i) {
        CHECK(out.productions[i].id == i);
    }
}

// Test 3: Multi-level left factoring (nested shared prefixes)
void testMultiLevelLeftFactoring() {
    Grammar g;
    g.start_symbol = "S";
    g.nonterminals = {"S"};
    g.terminals = {"a", "b", "c", "d", "e"};
    g.productions = {
        {0, "S", {T("a"), T("b"), T("c")}},
        {1, "S", {T("a"), T("b"), T("d")}},
        {2, "S", {T("a"), T("e")}}
    };

    const Grammar out = GrammarTransformer{}.transform(g);

    CHECK(!hasLeftRecursion(out));
    CHECK(!hasCommonPrefix(out));
    CHECK(out.nonterminals.size() == 3); // S, S_LF_PRIME, S_LF_PRIME_PRIME
}

// Test 4: Combined transformation eliminates LL(1) conflicts in ParseTableBuilder
void testCombinedEliminatesConflicts() {
    Grammar raw;
    raw.start_symbol = "E";
    raw.nonterminals = {"E"};
    raw.terminals = {"+", "-", "id", "(", ")"};
    raw.productions = {
        {0, "E", {NT("E"), T("+"), T("id")}},
        {1, "E", {NT("E"), T("-"), T("id")}},
        {2, "E", {T("id"), T("("), NT("E"), T(")")}},
        {3, "E", {T("id")}}
    };

    const Grammar transformed = GrammarTransformer{}.transform(raw);
    CHECK(!hasLeftRecursion(transformed));
    CHECK(!hasCommonPrefix(transformed));

    // Transformed grammar:
    // E -> 'id' E_LF_PRIME E_PRIME
    // E_LF_PRIME -> '(' E ')' | \L
    // E_PRIME -> '+' 'id' E_PRIME | '-' 'id' E_PRIME | \L
    FirstFollowSets sets;
    sets.first = {
        {"E", {"id"}},
        {"E_LF_PRIME", {"(", kEpsilon}},
        {"E_PRIME", {"+", "-", kEpsilon}}
    };
    sets.follow = {
        {"E", {")", kEndOfInput}},
        {"E_LF_PRIME", {"+", "-", ")", kEndOfInput}},
        {"E_PRIME", {")", kEndOfInput}}
    };

    const ParseTable table = ParseTableBuilder{}.build(transformed, sets);
    CHECK(!hasTableConflict(table));
}

// Test 5: Already-LL(1) grammar remains unchanged
void testIdempotentOnLl1Grammar() {
    Grammar g;
    g.start_symbol = "S";
    g.nonterminals = {"S", "A"};
    g.terminals = {"a", "b"};
    g.productions = {
        {0, "S", {T("a"), NT("A")}},
        {1, "A", {T("b")}},
        {2, "A", {}}
    };

    const Grammar out = GrammarTransformer{}.transform(g);
    CHECK(out.nonterminals == g.nonterminals);
    CHECK(out.productions.size() == g.productions.size());
}

} // namespace

int main() {
    testDirectLeftRecursion();
    testIndirectLeftRecursion();
    testMultiLevelLeftFactoring();
    testCombinedEliminatesConflicts();
    testIdempotentOnLl1Grammar();
    std::cout << "PASS: all GrammarTransformer bonus tests passed\n";
    return 0;
}