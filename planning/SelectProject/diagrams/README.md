# UF-SP-01 diagrams

- [UF-SP-01 activity](UF-SP-01-activity.md) — code-level create/open/save/recent-project activity refined with actual repository function names, persisted effects and source references.
- [UF-SP-01 module structure](UF-SP-01-module-structure.md) — actual UI, application, model/view, workspace metadata and persistence modules with interfaces and ownership.

| Step | Relevant artifact and evidence |
|---|---|
| DS-01 — UC and scope review | [UC and scope](../SelectProject-Plan.md#1-need-uc-review-and-solution-independent-scope); [activity](UF-SP-01-activity.md) and [structure](UF-SP-01-module-structure.md) are realization context only. |
| DS-02 — system test derivation/RED | [Test plan](../SelectProject-Plan.md#4-test-first-system-and-realization-tests), [RED record](../SelectProject-Plan.md#6-red-evidence-and-development-plan); [activity](UF-SP-01-activity.md) illustrates candidate flows. |
| DS-03 — functional scope/interfaces | [Scope and ports](../SelectProject-Plan.md#2-functional-scope-ports-and-stores), [canonical requirements](../../../.sysml/requirements.sysml), [requirement model tests](../../../tests/SysMLModelTests.cpp); [structure diagram](UF-SP-01-module-structure.md). |
| DS-04 — initial architecture/refinement | [Initial scope element and relationships](../SelectProject-Plan.md#3-canonical-sysml-v2-requirements-and-scope-element), [project entry point](../../../.sysml/project.sysml), [application structure](../../../.sysml/structure.sysml), [requirements](../../../.sysml/requirements.sysml); [activity](UF-SP-01-activity.md), [structure diagram](UF-SP-01-module-structure.md), [view companion](../ViewsAndViewpoints.sysml). |
| DS-05 — allocation/realization | [Allocation](../SelectProject-Plan.md#swhw-allocation), [tests](../../../tests/SysMLModelTests.cpp); [structure diagram](UF-SP-01-module-structure.md), [activity](UF-SP-01-activity.md). |
| DS-06 — integration/system verification | [Gates](../SelectProject-Plan.md#reuse-and-integration-gates), [test target](../../../tests/CMakeLists.txt), [app project](../../../UveSysML2.vcxproj); [activity](UF-SP-01-activity.md), [structure](UF-SP-01-module-structure.md). |
| DS-07 — safety/evidence assessment | [Safety](../SelectProject-Plan.md#7-safety-obligations), [assessment](../SelectProject-Plan.md#8-uf-scoped-aspice-evidence-assessment); both diagrams are context only. |
| DS-08 — bidirectional traceability | [Traceability](../SelectProject-Plan.md#9-bidirectional-traceability-and-change-impact), [step evidence/status/gaps](../SelectProject-Plan.md#10-development-step-evidence-map); both diagrams link back to the map. |

The diagrams are evidence-grounded planning views. They do not assert UC review completion, app-level UI test completion, safety assessment or ASPICE conformance.
