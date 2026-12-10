# Phase 2: Team Split

Phase 2 is an LL(1) parser generator. Each student owns one core module and
one complete additional deliverable. The additional deliverables are assigned
to one person each; they are not split into sub-tasks.

| Student | Main module | Additional deliverable |
| --- | --- | --- |
| 1 | Grammar structures, grammar reader, and the LL(1) Java-subset grammar | Write and assemble the complete project report, including all modules, algorithms, results, and assumptions. |
| 2 | FIRST and FOLLOW calculation | Complete the command-line integration: arguments, file handling, pipeline execution, output, and user-facing errors. |
| 3 | Predictive table and LL(1) conflict detection | Complete the bonus: automatic left-recursion removal and left factoring, including its own validation on the discussion grammar. |
| 4 | Predictive parser, panic-mode recovery, and leftmost derivation | Complete the end-to-end checks for the required Java grammar and sample, including valid input, syntax errors/recovery, EOF, and a non-LL(1) grammar. |

Each owner should make their module usable with hand-built inputs while the
other modules are in progress. The CLI and end-to-end owners can use the
committed interfaces and shared grammar fixture as their contracts. The bonus
owner should begin transformation work after the required pipeline is
integrated. Other students can provide technical details when asked, but the
assigned owner completes their whole deliverable.

## Shared grammar contract

The interfaces in `src/parser/grammar.hpp`, `first_follow.hpp`, and
`parse_table.hpp` are the shared contract. Keep them small so each module can be
worked on with hand-built `Grammar` values while the grammar reader is in
progress.

- `Grammar` stores the start symbol, ordered terminal and nonterminal names,
  and ordered productions. The first production's LHS is the start symbol.
- Each `Production` has a stable, zero-based ID equal to its position in
  `Grammar::productions`, an LHS name, and an RHS vector of `GrammarSymbol`s.
- A `GrammarSymbol` is either a terminal or a nonterminal. An epsilon
  production has an empty RHS; `\L` is only its spelling in the grammar file.
- FIRST and FOLLOW sets are keyed by nonterminal name. FIRST uses `\L` for
  epsilon; FOLLOW(start) includes `$`. `$` is the internal end-of-input marker,
  not a grammar terminal or scanner token.
- Parse-table keys are `(nonterminal, lookahead token type)`. Each cell stores
  production IDs: no ID means an error entry and multiple IDs mean an LL(1)
  conflict.
- Grammar-file terminals are written in single quotes. After removing the
  quotes and processing escapes, the terminal name must exactly equal
  `ScannedToken::type`; do not match a token's source lexeme instead.

### Phase 1 terminal names

These are the token types emitted by the current Phase 1 rules:

| Input text | Grammar terminal / token type |
| --- | --- |
| identifier | `'id'` |
| integer or decimal number | `'num'` |
| `==`, `!=`, `<`, `<=`, `>`, `>=` | `'relop'` |
| `=` | `'assign'` |
| `+`, `-` | `'addop'` |
| `*`, `/`, `%` | `'mulop'` |
| `|` | `'orop'` |
| `&&` | `'andop'` |
| `boolean`, `int`, `float`, `class`, `public`, `private`, `protected`, `if`, `else`, `while` | Their exact spelling, such as `'int'` |
| `;`, `,`, `(`, `)`, `{`, `}` | Their exact spelling, such as `';'` or `'{'` |

The shared Phase 1 rules now emit the keyword and operator token types above.
Use `id` and `num` in the grammar even where the PDF's damaged CFG says
`IDENTIFIER` or `NUMBER`. Operators grouped by the lexer (`relop`, `addop`,
`mulop`, `orop`, `andop`, `assign`) must use those group names in the grammar.
The ready-to-use LL(1) Java subset grammar and a sample program are in
`src/parser/test_files/`.

The parser consumes tokens by calling `Scanner::nextToken()`; `std::nullopt`
means end of input and is represented internally as `$`.

