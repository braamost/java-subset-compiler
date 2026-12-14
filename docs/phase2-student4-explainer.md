# Phase 2 — Student 4: Parser and End-to-End Checks

This note explains the code owned by Student 4: the predictive parser, its
error recovery and derivation trace, and the end-to-end test program.

## Where the work lives

- `src/parser/parser.hpp` declares `Parser` and `ParseResult`.
- `src/parser/parser.cpp` implements the parse loop.
- `src/parser/tests/test_parser.cpp` exercises the scanner-to-parser path.
- `CMakeLists.txt` registers that executable with CTest as
  `parser_end_to_end`.

The parser receives a `Grammar`, its `FirstFollowSets`, a `ParseTable`, and a
Phase 1 `Scanner`. The grammar, sets, and table are passed by `const` reference
so the parser can read them without copying. The scanner is a mutable reference
because parsing consumes its input. Its `nextToken()` method returns an
`optional<ScannedToken>`: a token when one is available, or `std::nullopt` at
end of input.

## Predictive parse loop

The parser keeps two pieces of state:

1. A stack, initialized with `$` underneath the grammar's start symbol.
2. One lookahead token from the scanner.

Each iteration examines the stack's top symbol:

- If it is a terminal and matches the lookahead token's `type`, the parser pops
  it and asks the scanner for the next token. Token types are compared, not
  source lexemes. For example, `!=` is returned with type `relop`.
- If it is a nonterminal, the parser looks up `(nonterminal, lookahead type)`
  in the predictive table. The selected production ID indexes
  `Grammar::productions`.
- The parser pops the nonterminal and pushes the production's right side in
  reverse order. That puts the production's leftmost symbol on top, so it is
  processed next.
- An empty right side is epsilon. It adds no stack symbols; the grammar file
  writes it as `\L` and the in-memory production stores an empty vector.
- `$` matches only scanner EOF. If tokens remain after the start symbol has
  finished, they are reported as extra input and discarded through EOF.

The table is expected to have at most one production in each cell. The parser
reports a conflict if it is nevertheless given a cell with multiple IDs. The
CLI also checks for conflicts before starting the parse.

## Panic-mode recovery and diagnostics

When a nonterminal has no table entry for the lookahead:

- If the lookahead is in that nonterminal's FOLLOW set, or input has ended, the
  parser treats it as a synchronization point and pops the nonterminal.
- Otherwise, it reports the problem, discards one input token, and retries the
  same nonterminal. Repeating this eventually finds a usable token, a FOLLOW
  token, or EOF.

When a terminal on the stack does not match, the parser reports the expected
terminal and treats it as missing by popping it without consuming lookahead.
This lets a later valid token, such as `}` after a missing `;`, still be
processed. Every recovery step either pops a stack symbol or consumes a token,
so it cannot get stuck repeating the same state.

`ParseResult::errors` contains descriptive strings. A syntax error identifies
the expected grammar symbol and the actual token type and lexeme. EOF is
reported as `end of input`. For example:

```text
Parse Error: Expected terminal ';'; found '}' (})
Parse Error: No production for nonterminal 'EXPRESSION'; found ';' (;)
```

The scanner's lexical diagnostics identify the invalid character. For example,
an `@` is reported like this:

```text
Unrecognized character '@'
```

Non-printable input is shown as a byte in hexadecimal. After parsing, the parser
appends the scanner's rejected bytes to the parse result as readable messages.
`ParseResult::accepted` is true only when the parser reaches EOF with no syntax
or lexical errors. A recovered parse is therefore reported as not accepted,
even if the parser continued and found later statements.

## Leftmost derivation

`ParseResult::derivation` starts with the start symbol. Whenever the parser
expands a nonterminal, it replaces the leftmost nonterminal in a separate
sequence with the selected production's right side and records the new sequence.
It keeps already produced terminals in this sequence; the parser stack is
consumed during matching, but the derivation must retain those terminals.

For a successful parse, the final sequence contains the scanner's token types
in order. An empty sequence is displayed as `\L`. The CLI prints one form per
line.

For example, parsing the statement `x = 5;` eventually yields a terminal form
like:

```text
id assign num ;
```

This uses the agreed token names: the actual identifier lexeme `x` has type
`id`, and the number `5` has type `num`.

## End-to-end checks

The test executable builds the lexer once from
`src/lexer/test_files/phase1.rules`, reads the shared grammar, calculates its
sets and table, then tests:

- The Java-subset class sample and the Phase 1 sample program parse, produce no
  errors, and derive the same terminal sequence the scanner returns.
- A missing expression reports a syntax error and parsing resumes at a later
  valid `while` statement.
- Missing input at EOF is reported and parsing terminates.
- A scanner lexical error is included in the parse diagnostics and prevents
  acceptance.
- A deliberately ambiguous grammar produces a table conflict.

Once the grammar reader, FIRST/FOLLOW calculator, and table builder are
implemented, build the test executable and run the registered check with:

```sh
cmake --build build --target test_parser
ctest --test-dir build --output-on-failure
```

These checks are prepared but have not been run yet.

## Discussion points

- **Why one lookahead token?** The generated table is for LL(1), so one token
  type selects a production for each nonterminal.
- **Why is EOF on the stack?** It makes acceptance require both a completed
  start symbol and consumed input through EOF; trailing tokens cannot be
  silently accepted.
- **Why pass FOLLOW sets to the parser?** They provide synchronization tokens
  for panic-mode recovery when a table entry is missing.
- **Why keep a separate derivation sequence?** The stack is consumed as parsing
  proceeds; the derivation must keep already-produced terminals visible.
- **What does an error mean for the result?** Recovery may continue to report
  later errors and parse later statements, but any lexical or syntax error
  makes `accepted` false.

