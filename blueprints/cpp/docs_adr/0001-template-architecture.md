# ADR 0001: Adoption of the Zajfan Engineering Standard

## Status
Accepted

## Context
Projects across the ecosystem previously suffered from inconsistent layout, ad-hoc build scripts, raw pointer management, un-nested conditional branching, and a lack of unified automated quality/security enforcement.

## Decision
We adopt the **Zajfan Engineering Standard & Architectural Constitution** (Version 1.0.0).

All components in this repository must adhere to:
1. **Target-based modern CMake** with standard compiler warning flags and sanitizers.
2. **Explicit Result types** (`std::expected`) for expected domain errors; zero exception leaks across boundaries.
3. **No black-hole naming** (`Manager`, `Helper`, `Utils` are strictly prohibited).
4. **Boundary validation** and defense against DoS / memory exhaustion (Pillar 10).
5. **Linear guard clauses** with maximum 2 levels of indentation.
6. **Automated mechanical enforcement** via `.clang-format`, `.clang-tidy`, and `.pre-commit-config.yaml`.

## Consequences
- Code is predictable, verifiable, and safe from common memory and logical vulnerabilities.
- Boilerplate and ambient files in the root directory are eliminated.
- Automated CI gates prevent any PR from merging if warnings or sanitizer violations exist.
