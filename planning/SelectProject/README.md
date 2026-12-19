# Select project planning package

This is the UF-SP-01 ASPICE TDD planning package for **UF `UF-SP-01` — Select project**. It separates the solution-independent UC scope, implementation realization evidence, planned tests, requirements/refinement, safety obligations and UF-scoped assessment.

## Artifacts

- [Select project plan](SelectProject-Plan.md) — UC review, scope, SysML v2 requirement concepts, test-first plan, refinement, safety obligations, development parts, assessment scaffold and bidirectional traceability.
- [Canonical project requirements](../../.sysml/requirements.sysml) — Project management requirement usages and their reusable definition.
- [SysML project entry point](../../.sysml/project.sysml) — imports the requirements and application structure resources.
- [Application structure](../../.sysml/structure.sysml) — initial application scope element and owned Select project action.
- [SelectProject.sysml](SelectProject.sysml) — planning model package shell; no product structure or behavior is asserted.
- [ViewsAndViewpoints.sysml](ViewsAndViewpoints.sysml) — companion with the application's built-in viewpoint definitions and empty planned Activity Relationships and Static Structure view usages.
- [UF-SP-01 diagrams](diagrams/README.md) — evidence-grounded Mermaid activity using actual implemented function names.

## Status and limits

The package is partly resolved by implementation but remains draft/pending review. The focused Debug x64 `SysMLModelTests` suite passed 56/56, covering recent-project behavior, workspace generation, same-directory imports, source ownership, conflict handling, destination safety and the actual requirements/project-model fixtures; the Debug x64 WinUI application project also built. No app-level UI/system test or independent SysML semantic validation has been recorded; no safety classification, design review, reuse candidate, ASPICE evidence decision or ISO 26262 conformance is claimed. Open questions and evidence gaps in the plan are release blockers for the affected work products.

The view definitions are copied from the repository's `ViewpointRules.cpp`; the application currently describes its parser as a supported subset, not a complete SysML v2 parser or validator. These planning artifacts therefore require review with the project's modeling toolchain before they are treated as validated models.
