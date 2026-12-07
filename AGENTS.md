# Project rules

## Code style

- Use UTF-8, LF, and C23 (`-std=gnu23`) for ESP-IDF v6.1. Prefer standard C; use GNU extensions only when needed.
- Keep functions under 100 lines and files under 500 lines.
- Declare and initialize variables near first use; keep related operations together.
- Separate logical steps with a single blank line, including within nested loops: setup, data preparation, rendering, and final output are distinct steps.
- Add a blank line after a guard or loop when the following code starts a new step; do not add one mechanically after every block.
- Keep each step's declarations, calculations, calls, and related state updates together. Do not separate individual statements or declarations from their immediate use just for spacing.
- Give functions one responsibility. Extract cohesive logic, not trivial helpers just to shorten code.
- Keep the main loop focused on events, deadlines, and rendering; separate key handling and drawing decisions.
- Group related state in small structs and update consistent fields together.
- Prefer guard clauses over deep nesting, and switches or named helpers over nested ternaries.
- Use descriptive names, include units in duration names, and remove unused includes.
- Always brace `if`/`else`, `for`, `while`, and `do` bodies, including single statements. Put the body and closing brace on separate lines; `.clang-format` enforces this style.
- Use `.clang-format` for mechanical formatting (braces, indentation, line length, include grouping, and blank-line limits). Choose logical-step separators manually; the formatter cannot infer them.

## Changes and verification

- Preserve behavior and module boundaries during refactors unless a requested change or concrete bug requires otherwise.
- Before saving changed C files and headers, format them with the repository `.clang-format`. Verify with `clang-format --dry-run --Werror main/*.c main/*.h`.
- Build refactors with ESP-IDF. Report build and hardware validation separately, and identify unimplemented hardware adapters.
- Do not add Python or C/C++ tests unless requested.
