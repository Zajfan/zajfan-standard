# Ecosystem Project Ledger
**Purpose:** Living roadmap and manual audit log for all projects in `/run/media/zajferx/Data/dev/` and `/home/zajferx/`.

---

## 📊 Project Status Matrix

| Project | Tech Stack | Current Tier / Role | Audit Status | Priority / Next Step |
| :--- | :--- | :--- | :--- | :--- |
| **`zajfan-standard`** | Multi | Central Hub & Constitutions | ✅ Ready | Continuous reference hub |
| **`The-No-hands-Company`** | C++ / CMake | Systems / GameDev Platform | ⏳ Pending Audit | Review against `cpp_audit_sheet.md` |
| **`manager`** | Rust | Tooling & Multi-crate Engine | ⏳ Pending Audit | Review against `rust_audit_sheet.md` |
| **`StrudelLang`** | TS / Rust (Tauri) | Custom Language & Audio Engine | ⏳ Pending Audit | Review against `language_security_audit.md` |
| **`project_template`** | C++ | Historical C++ template | 📦 Archived | Preserved as historical reference |
| **`Nexus-Systems` (80 Apps)**| Multi / Services | Microservices & Platform Shells | 📋 Audited (2026-06-10) | Phase in contract upgrades by hand |
| **`sodervidinge`** | Python / Web | Domain application | ⏳ Pending Audit | Review root hygiene & error models |
| **`compression`** | C++ / Rust | Algorithmic systems | ⏳ Pending Audit | Review bounds checking & memory safety |

---

## 📝 Manual Audit Log

### How to Log an Audit Session:
When you sit down to inspect and refactor a module in a project:
1. Note the date and target project.
2. Note which files were checked.
3. Record what changes were made (e.g., removed `Manager` names, added guard clauses, converted raw pointers to spans).
4. Update the score on the 11-point rubric.
