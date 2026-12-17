# The Zajfan Standard Hub (`zajfan-standard`)
**Location:** `/run/media/zajferx/Data/dev/zajfan-standard/`
**Purpose:** The central repository for architectural constitutions, blueprints, hand-audit rubrics, and guidelines to Zajfan-itify every project across the ecosystem.

---

## 🏛️ Core Philosophy

1. **Human Craftsmanship Over Blind Automation:**
   - Automation scripts frequently mangle subtle logic, edge cases, and working in-variants.
   - Code is reviewed and evolved by human hands, line-by-line. Tooling exists strictly to advise and inform, never to mutate code autonomously.
2. **Defensive Architecture & Non-Malicious Intent:**
   - Systems are designed so they cannot be exploited, weaponized, or hijacked.
   - Bounded memory views, capability-based sand-boxing for run-times, and hermetic dependency trees.
3. **The 11 Pillars:**
   - Complete rules codified in [ZAJFAN_ENGINEERING_STANDARD.md](file:///run/media/zajferx/Data/dev/zajfan-standard/ZAJFAN_ENGINEERING_STANDARD.md).

---

## 📂 Directory Layout

```text
zajfan-standard/
├── ZAJFAN_ENGINEERING_STANDARD.md   # The Master Architectural Constitution (11 Pillars)
├── README.md                        # This document
├── project_ledger.md                # Status and audit roadmap for all projects in /dev
├── rubrics/                         # Hand-audit checklists for human review
│   ├── universal_rubric.md          # The 11-point universal scorecard
│   ├── cpp_audit_sheet.md           # C++20/23 systems & memory audit
│   ├── rust_audit_sheet.md          # Rust workspace & crates audit
│   └── language_security_audit.md   # Runtime sandboxing & DSL security audit
└── blueprints/                      # Hand-crafted reference implementations
    ├── cpp/                         # Clean C++ reference (include, src, tests)
    ├── rust/                        # Clean Rust multi-crate reference
    └── service/                     # Clean contract-first service reference
```

---

## 🧭 How to "Zajfan-itify" a Project

1. Open the project in question.
2. Select the matching review sheet in `rubrics/`.
3. Walk through the code by hand, checking in-variants, naming, guard clauses, error modeling, and security boundaries.
4. Record progress and notes in `project_ledger.md`.
