#include "grammar_transformer.hpp"

#include <algorithm>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace {

using Rhs = std::vector<GrammarSymbol>;

bool sameSymbol(const GrammarSymbol& a, const GrammarSymbol& b) {
    return a.kind == b.kind && a.name == b.name;
}

bool sameRhs(const Rhs& a, const Rhs& b) {
    if (a.size() != b.size()) {
        return false;
    }
    for (std::size_t i = 0; i < a.size(); ++i) {
        if (!sameSymbol(a[i], b[i])) {
            return false;
        }
    }
    return true;
}

void appendUniqueRhs(std::vector<Rhs>& list, const Rhs& candidate) {
    for (const Rhs& existing : list) {
        if (sameRhs(existing, candidate)) {
            return;
        }
    }
    list.push_back(candidate);
}

bool startsWithNonterminal(const Rhs& rhs, const std::string& nonterminal) {
    return !rhs.empty() &&
           rhs.front().kind == SymbolKind::nonterminal &&
           rhs.front().name == nonterminal;
}

bool hasPrefix(const Rhs& rhs, const Rhs& prefix) {
    if (prefix.size() > rhs.size()) {
        return false;
    }
    for (std::size_t i = 0; i < prefix.size(); ++i) {
        if (!sameSymbol(rhs[i], prefix[i])) {
            return false;
        }
    }
    return true;
}

std::size_t commonPrefixLength(const Rhs& a, const Rhs& b) {
    const std::size_t limit = std::min(a.size(), b.size());
    std::size_t len = 0;
    while (len < limit && sameSymbol(a[len], b[len])) {
        ++len;
    }
    return len;
}

std::string makeFreshNonterminal(const std::string& base,
                                 std::set<std::string>& used_names) {
    std::string candidate = base + "_PRIME";
    if (used_names.insert(candidate).second) {
        return candidate;
    }
    std::size_t counter = 1;
    while (true) {
        candidate = base + "_" + std::to_string(counter++);
        if (used_names.insert(candidate).second) {
            return candidate;
        }
    }
}

void eliminateImmediateLeftRecursion(
    const std::string& nonterminal,
    std::vector<std::string>& nt_order,
    std::map<std::string, std::vector<Rhs>>& rules,
    std::set<std::string>& used_names) {
    const std::vector<Rhs>& current = rules[nonterminal];
    std::vector<Rhs> alphas; 
    std::vector<Rhs> betas; 

    for (const Rhs& rhs : current) {
        if (startsWithNonterminal(rhs, nonterminal)) {
            Rhs alpha(rhs.begin() + 1, rhs.end());
            if (!alpha.empty()) { 
                appendUniqueRhs(alphas, alpha);
            }
        } else {
            appendUniqueRhs(betas, rhs);
        }
    }

    if (alphas.empty()) {
        return;
    }

    const std::string prime = makeFreshNonterminal(nonterminal, used_names);
    const GrammarSymbol prime_sym{SymbolKind::nonterminal, prime};

    std::vector<Rhs> new_a_rules;
    if (betas.empty()) {
        // Pure left-recursive nonterminal fallback: A -> A'
        new_a_rules.push_back(Rhs{prime_sym});
    } else {
        for (const Rhs& beta : betas) {
            Rhs updated = beta;
            updated.push_back(prime_sym);
            appendUniqueRhs(new_a_rules, updated);
        }
    }

    std::vector<Rhs> prime_rules;
    for (const Rhs& alpha : alphas) {
        Rhs updated = alpha;
        updated.push_back(prime_sym);
        appendUniqueRhs(prime_rules, updated);
    }
    prime_rules.push_back(Rhs{}); // \L

    rules[nonterminal] = std::move(new_a_rules);
    rules[prime] = std::move(prime_rules);

    const auto pos = std::find(nt_order.begin(), nt_order.end(), nonterminal);
    if (pos != nt_order.end()) {
        nt_order.insert(pos + 1, prime);
    } else {
        nt_order.push_back(prime);
    }
}

void leftFactorAll(std::vector<std::string>& nt_order,
                   std::map<std::string, std::vector<Rhs>>& rules,
                   std::set<std::string>& used_names) {
    for (std::size_t idx = 0; idx < nt_order.size(); ++idx) {
        const std::string nonterminal = nt_order[idx];

        while (true) {
            std::vector<Rhs>& alts = rules[nonterminal];
            Rhs best_prefix;
            std::size_t best_match_count = 0;
            for (std::size_t i = 0; i < alts.size(); ++i) {
                for (std::size_t j = i + 1; j < alts.size(); ++j) {
                    const std::size_t len = commonPrefixLength(alts[i], alts[j]);
                    if (len == 0) {
                        continue;
                    }
                    Rhs candidate(alts[i].begin(), alts[i].begin() + static_cast<std::ptrdiff_t>(len));
                    std::size_t count = 0;
                    for (const Rhs& alt : alts) {
                        if (hasPrefix(alt, candidate)) {
                            ++count;
                        }
                    }
                    if (len > best_prefix.size() ||
                        (len == best_prefix.size() && count > best_match_count)) {
                        best_prefix = std::move(candidate);
                        best_match_count = count;
                    }
                }
            }

            if (best_prefix.empty()) {
                break;
            }

            const std::string factored_nt = makeFreshNonterminal(nonterminal + "_LF", used_names);
            const GrammarSymbol factored_sym{SymbolKind::nonterminal, factored_nt};

            std::vector<Rhs> updated_alts;
            std::vector<Rhs> factored_alts;
            bool inserted_factored = false;

            for (const Rhs& alt : alts) {
                if (hasPrefix(alt, best_prefix)) {
                    if (!inserted_factored) {
                        Rhs head = best_prefix;
                        head.push_back(factored_sym);
                        appendUniqueRhs(updated_alts, head);
                        inserted_factored = true;
                    }
                    Rhs suffix(alt.begin() + static_cast<std::ptrdiff_t>(best_prefix.size()), alt.end());
                    appendUniqueRhs(factored_alts, suffix);
                } else {
                    appendUniqueRhs(updated_alts, alt);
                }
            }

            rules[nonterminal] = std::move(updated_alts);
            rules[factored_nt] = std::move(factored_alts);

            const auto pos = std::find(nt_order.begin(), nt_order.end(), nonterminal);
            if (pos != nt_order.end()) {
                nt_order.insert(pos + 1, factored_nt);
            } else {
                nt_order.push_back(factored_nt);
            }
        }
    }
}

} // namespace

Grammar GrammarTransformer::transform(const Grammar& grammar) const {
    if (grammar.productions.empty()) {
        return grammar;
    }

    std::vector<std::string> original_nts;
    std::set<std::string> seen_nts;
    for (const std::string& nt : grammar.nonterminals) {
        if (seen_nts.insert(nt).second) {
            original_nts.push_back(nt);
        }
    }
    for (const Production& prod : grammar.productions) {
        if (seen_nts.insert(prod.left).second) {
            original_nts.push_back(prod.left);
        }
    }

    std::set<std::string> used_names = seen_nts;
    for (const std::string& term : grammar.terminals) {
        used_names.insert(term);
    }

    std::map<std::string, std::vector<Rhs>> rules;
    for (const Production& prod : grammar.productions) {
        appendUniqueRhs(rules[prod.left], prod.right);
    }

    std::vector<std::string> nt_order = original_nts;

    for (std::size_t i = 0; i < original_nts.size(); ++i) {
        const std::string& ai = original_nts[i];

        for (std::size_t j = 0; j < i; ++j) {
            const std::string& aj = original_nts[j];
            std::vector<Rhs> expanded;
            for (const Rhs& rhs : rules[ai]) {
                if (startsWithNonterminal(rhs, aj)) {
                    const Rhs gamma(rhs.begin() + 1, rhs.end());
                    for (const Rhs& delta : rules[aj]) {
                        Rhs combined = delta;
                        combined.insert(combined.end(), gamma.begin(), gamma.end());
                        appendUniqueRhs(expanded, combined);
                    }
                } else {
                    appendUniqueRhs(expanded, rhs);
                }
            }
            rules[ai] = std::move(expanded);
        }

        eliminateImmediateLeftRecursion(ai, nt_order, rules, used_names);
    }

    leftFactorAll(nt_order, rules, used_names);

    // Step 3: Reconstruct the Grammar with sequential zero-based production IDs.
    Grammar result;
    result.start_symbol = grammar.start_symbol.empty()
                              ? grammar.productions.front().left
                              : grammar.start_symbol;
    result.terminals = grammar.terminals;

    std::size_t next_id = 0;
    for (const std::string& nt : nt_order) {
        const auto it = rules.find(nt);
        if (it == rules.end() || it->second.empty()) {
            continue;
        }
        result.nonterminals.push_back(nt);
        for (const Rhs& rhs : it->second) {
            result.productions.push_back(Production{next_id++, nt, rhs});
        }
    }

    return result;
}