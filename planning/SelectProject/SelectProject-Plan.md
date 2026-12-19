# UF-SP-01 — Select project

**Status:** implementation realization package, planning draft, not reviewed or approved.
**Scope:** UF-SP-01 only. **Development level:** application-feature analogue at Vehicle Level for the UC, followed by planned/reflected SW realization where implementation evidence exists.
**Safety status:** unassessed. No ASIL, QM, safe state, safety mechanism or ISO 26262/ASPICE conformance claim is made.

Related artifacts: [package index](README.md), [canonical user requirements](../../.sysml/requirements.sysml), [project entry point](../../.sysml/project.sysml), [application structure](../../.sysml/structure.sysml), [requirements index](UserRequirements.md), [planning model shell](SelectProject.sysml), [viewpoint companion](ViewsAndViewpoints.sysml).
Related diagram: [UF-SP-01 implemented activity](diagrams/UF-SP-01-activity.md).

## 1. Need, UC review and solution-independent scope

| ID | Record |
|---|---|
| NEED-SP-01 | User need: make a general selection where “new” and “open existing” are available and add/reference an existing menu item for activation. |
| UF-SP-01 | Stable UF name/reference: **Select project**. |
| UC-SP-01 | Precondition: application has started. Initial state: project-selection view. New creates a project in a missing/creatable or existing empty directory; reject nonempty or uncreatable targets. Open existing opens a project or `.sysml` file from a populated directory. Show up to five recent projects with name and location; successfully loaded/opened projects and successfully saved new projects enter recents. A recent project can be right-clicked and marked “Make favourite”. Failed operations must not overwrite existing user files or show success. The canonical identified requirements and unresolved implementation details are recorded in [requirements.sysml](../../.sysml/requirements.sysml). |

UC-SP-01 incorporates the clarified New/Open, recent and favourite actions, but is not fully baselined: “available”, the empty-state interpretation, the existing menu item's identity/location, complete outputs, cancellation and failure oracles are still open.

The current initial view shows New, Open existing and Recent projects (or “No recent projects”); there is no separate available-project or favorite-project list. Favorites are confirmed as a right-click action on a recent item, but favorite state/persistence and presentation semantics remain unimplemented/unresolved. New from the initial view defaults to “Model project”; File > New retains the blank SysML-file default.

The New target rule applies only to New: missing/creatable and existing empty directories are allowed; nonempty, uninspectable or uncreatable destinations fail before model loading and recency update. Open existing remains file-based (`.uveproject.json` or `.sysml`) and accepts populated directories as explicitly confirmed. The user-selected Option A requires the base structure in `ProjectName.sysml` with the views companion while retaining multi-file capability; the current generator still puts structure in a separate `Structure.sysml`, so that realization gap is recorded but not implemented in this directory-correction task.

### Vehicle/application-level scope

Human-facing feature FEAT-SP-01 is project selection and activation. The user stimulus is a selection/activation action. The information produced is the initial project-selection view and recent-project presentation. Information retained for later use is not asserted generally; retained project metadata and recent-project identity are implementation decisions only for the realized feature.

One system function group SFG-SP-01 groups the UF. No devices, implementation classes, persistence technology or safety mechanism is selected in this section. The parser-supported application views remain planning projections, not EAST-ADL VehicleFeature semantics.

## 2. Functional scope, ports and stores

| ID | Kind | Contract/status |
|---|---|---|
| FEAT-SP-01 | Human-facing feature | Project selection and activation. Scope: initial view and project selection/open/create actions. |
| SFG-SP-01 | System function group | Exactly one group for UF-SP-01. |
| PORT-SP-IN-01 | User input port; user → feature | Stimulus classes: New, Open existing, recent-project selection, existing menu activation, and right-click recent item → “Make favourite”. Payload type and complete activation contract remain TBD. |
| PORT-SP-OUT-01 | Selection-view output port; feature → user | Initial selection view, recent entries and favourite selection. Payload/display contract, available-project category and empty-state semantics require review. |
| STORE-SP-WORKSPACE-01 | Project-data store | Project metadata and multi-file project resources. Managed only by SUB-SP-WORKSPACE-01; access through its ports. Current realization: `.uveproject.json`, main `.sysml`, separate `Structure.sysml`, `ViewsAndViewpoints.sysml`, and matching layout sidecar. User-confirmed Option A targets base structure in `ProjectName.sysml` plus views companion; current mismatch is recorded. |
| STORE-SP-RECENT-01 | Recent-project store | Persisted recent list of at most five name/location entries. Managed only by SUB-SP-RECENT-01; all access through its ports. Implementation realization: `%LOCALAPPDATA%\UveSysML2\recent-projects.json`. |

STORE-SP-WORKSPACE-01 and STORE-SP-RECENT-01 are implementation-established stores. Favorite selection is a confirmed user action, but favorite persistence/representation is not implemented or specified. No separate `available` store is asserted.

## 3. Canonical SysML v2 requirements and scope element

The normative user-requirement text is in [`.sysml/requirements.sysml`](../../.sysml/requirements.sysml), in package `requirements::ProjectManagement`. It has one reusable `requirement def ProjectManagementRequirement` and eight individually identified project requirement usages (`UR-SP-PM-01` through `UR-SP-PM-08`). [`.sysml/project.sysml`](../../.sysml/project.sysml) is the model entry point; its `private import` declarations link the same-directory `requirements.sysml`, `structure.sysml`, and `ViewsAndViewpoints.sysml` resources. These are imports, not containment. The companion contains the four viewpoint/view-definition pairs available in `ViewpointRules.cpp`; no view usage was requested or added.

The initial SYS.3 scope element is represented in [`.sysml/structure.sysml`](../../.sysml/structure.sysml) by `part def UveSysML2Application` and `part application : UveSysML2Application`. The known user function is represented as the owned `action def SelectProject`. This is a deliberately small initial model: no internal decomposition, ports, stores, safety behavior, or unconfirmed application architecture is asserted.

These `.sysml` files document the UveSysML2 application itself; they are not files generated for a user-created project. UR-SP-PM-04's `ProjectName.sysml` plus views companion remains the separate New-project file-layout requirement and is still not implemented by the generator.

The toolkit metamodel calls a logical system element `ELEM`; `SYSE` is not its documented ID prefix. `ELEM-SP-01` is an optional planning cross-reference only, not SysML syntax. It maps to the application scope element in `structure.sysml`, which carries UF-SP-01 in the initial architecture. Each of the eight project requirement usages explicitly declares `subject system : structure::UveSysML2Application;`, targeting the application part definition. This subject/type relationship identifies scope and the intended test target, not satisfaction. No SysML verification case or `verify` relationship is modeled; C++ tests remain separate module evidence, and no test result proves requirement conformance.

The app's focused regression tests open the real requirements file and the project entry point, then check requirement identities/text, imported source paths, the application element, the owned action, and the visible requirement subject. The parser exposes this supported SysML subset and displays IDs/text in the Explorer/Properties panel; it is not a complete SysML v2 parser or semantic validator. Independent SysML syntax/semantic validation and architecture review remain open. No safety classification or compliance status is inferred.

Requirement and implementation status remain separate: the model is a source record, while module tests only verify the exact parser/import behavior they exercise. See [test evidence](#4-test-first-system-and-realization-tests), [safety obligations](#7-safety-obligations), and [traceability](#9-bidirectional-traceability-and-change-impact).

## 4. Test-first system and realization tests

RED evidence status is not “RED behavior passed”; it distinguishes unexecutable/planned tests from a demonstrated failing run.

| ID | Status/evidence | Stimulus | Expected output and stored effects |
|---|---|---|---|
| ST-SP-01 | Planned; RED status unexecutable until UC contract is baselined | Start app in no-project-ever-started state and inspect the initial view. | Reviewed initial view contract is TBD. Stored effect: none specified. No execution evidence. |
| ST-SP-02 | Planned failure-by-design; RED status unexecutable | Make the required initial selection output absent. | The app should fail the UC oracle as specified; currently no approved output oracle exists. No failure run claimed. |
| ST-SP-03 | Realization GREEN; module evidence only | Save six distinct projects then resave a duplicate location. | Five entries; duplicate first; no duplicate location; name/location JSON round-trip. GREEN: `SysMLModelTests::RecentProjectsKeepFiveAndMoveDuplicatesToFront`; focused suite 56/56 passed. |
| ST-SP-04 | Realization GREEN; module evidence only | Save temporary main model, companion, layout and metadata. | Required files exist and metadata resolves name/main/companion/layout. GREEN: `SysMLModelTests::ProjectWorkspaceCreatesCompatibleFilesAndMetadata`; focused suite 56/56 passed. |
| ST-SP-05 | Planned realization fail test | Inject a failure for one workspace save component. | No recency entry is added; status reports the failed component. Injection and external UI oracle remain TBD. |
| ST-SP-06 | Planned UI system test; not executed | Start with no open project; activate initial-view New/Open existing/recent and File menu actions; exercise dialog cancel, invalid extension and picker failures. | Initial-view New should default to Model project; File > New defaults to blank SysML. Open accepts project metadata or `.sysml`; failures should remain visible in status. Verify current behavior with UI automation/manual evidence; none recorded. Available/favorite presentation oracle remains TBD. |
| ST-SP-07 | Module realization GREEN; UI/system test not run | Create New in a new or empty destination; repeat with a nonempty, file, or uncreatable destination. | Success creates linked files; rejected destination preserves user data and returns no output path. GREEN: `CreateNewWorkspaceCreatesAndResolvesLinkedSysMLFiles`, `NewWorkspaceAcceptsEmptyDirectoryAndPreservesNonempty`, `SaveNewDoesNotOverwriteExistingFile`; added missing-parent case verified in focused 56/56 suite. Permission-denied/write-failure and no-recent UI oracles remain untested. Verify UR-SP-PM-02 and UR-SP-PM-08. |
| RT-SP-IMPORT-01 | Realization GREEN; historical RED, unreviewed | Open a project importing a same-directory `Resource.sysml` containing public and private definitions. | Resolves public elements and excludes private definitions. `ImportsResolveSameDirectoryResource` now passes; it failed before implementation. Focused suite 56/56 passed. Supports the multi-file capability in UR-SP-PM-04. |
| RT-SP-IMPORT-02 | Realization GREEN; historical RED, unreviewed | Open a project importing a missing resource and an invalid resource. | Imports remain unresolved with a diagnostic identifying the attempted file. `ImportsReportMissingResource` and `ImportsReportInvalidResource` now pass; both failed their filename diagnostics before implementation. Focused suite 56/56 passed. Supports the multi-file capability in UR-SP-PM-04. |
| RT-SP-IMPORT-03 | Realization GREEN; historical RED, unreviewed | Edit an imported element through the project model and save. | The owning file contains the edit; the project file retains its import. `ImportedElementEditSavesToOwningFile` now passes; it failed before save behavior was implemented. Focused suite 56/56 passed. Supports the multi-file capability in UR-SP-PM-04. |
| RT-SP-IMPORT-04 | Realization GREEN; historical RED, unreviewed | Change an imported source externally, then save an in-memory imported edit. | Save reports the conflict and preserves the user's edit in memory and the externally changed source. `ImportedSaveRejectsExternalChangesWithoutLosingEdit` passes; focused suite 56/56 passed. Supports the multi-file capability in UR-SP-PM-04. |
| RT-SP-REQ-01 | Realization GREEN; repository-model integration only | Open the actual `.sysml/requirements.sysml` fixture and project entry point. | Recognize the ProjectManagement package, reusable definition, eight requirement usages, declared IDs, exact `doc` text, and each usage's explicit subject. `ProjectEntryPointResolvesRequirementsAndSystemElement` verifies the referenced application part definition is visible. Focused suite 56/56 passed. Does not validate all SysML semantics or create SysML verification cases. |
| RT-SP-ARCH-01 | Realization GREEN; repository-model integration only | Open `.sysml/project.sysml`. | Resolve its same-directory imports and expose the application system element, owned `SelectProject` action, and requirement subject/type link. `ProjectEntryPointResolvesRequirementsAndSystemElement` passes; focused suite 56/56 passed. Does not assert satisfaction or validate UI manually. |
| ST-SP-08 | Planned system pass and failure-by-design; not executed | Open a project with multiple imported owners, edit across files, and inject a later-owner write failure. | Each successful write reaches its owner; failures are explicit and remaining edits stay available. Atomic rollback across multiple files is not implemented. Multi-file partial-write recovery and UI reporting remain gaps. |

RED run: worktree-specific Debug `SysMLModelTests` on 2026-12-19, 46/50 passed; four new import/edit tests failed as recorded above. The requirements fixture test first failed because the parser did not expose requirement usages; it passed after requirement definitions/usages, IDs, `doc` text and subject display were added. The project-entry integration test first failed because `.sysml/project.sysml` did not exist; it passed after the explicitly named entry point and structure model were added. The current Debug x64 focused suite passed 56/56, including import resolution, owner-routed editing, source-change conflict detection, project requirement loading, entry-point imports, linked-file creation, empty/nonempty destination handling and exclusive no-overwrite creation. The Debug x64 application project also built successfully. These are working-tree results, not revision-bound or UI/system evidence.

For each future output failure mode, create a dedicated fail test with stimulus, expected output and stored-effect oracle. `GAP-SP-OUT-FM-01` remains open until interface failure modes are approved.

## 5. Refinement, views and implementation allocation

The initial SYS.3 scope element is now represented by `ELEM-SP-01` (planning mapping only) as the `UveSysML2Application` part definition and `application` part usage in `.sysml/structure.sysml`; its owned `SelectProject` action corresponds to UF-SP-01. This establishes only the system boundary and function identity. No sub-function behavior, interfaces, stores, hazards or implementation allocation are invented; the remaining refinement is planned.

| ID | Sub-element/sub-function | Planned interfaces and responsibility |
|---|---|---|
| SUB-SP-SELECTION-01 | Project-selection presentation | User input to initial view/recent presentation; no store management responsibility. |
| SUB-SP-WORKSPACE-01 | Workspace manager | Owns STORE-SP-WORKSPACE-01. Creates/loads main model, companion, layout and metadata only through ports. |
| SUB-SP-RECENT-01 | Recent-project manager | Owns STORE-SP-RECENT-01. Add/load/save recent entries; access only through ports. |
| SUB-SP-MAIN-SAVE-01 | Main-save coordinator | Coordinates successful save sequence. Does not own a store. |
| SUB-SP-UI-01 | WinUI project-selection integration | Initial view, menu and recent selection controls; allocates selection stimuli to SUB-SP-SELECTION-01 and open/save actions to existing model behavior. |

Activity/view plan:

- `ViewsAndViewpoints.sysml` supplies repository-defined Activity Relationships and Static Structure planned views.
- Activity view: project-start/open/create/save/recent-display sequence is not complete because UC postconditions and cancellation remain TBD.
- Internal-block view: candidates SUB-SP-SELECTION-01, SUB-SP-WORKSPACE-01, SUB-SP-RECENT-01, SUB-SP-MAIN-SAVE-01 and SUB-SP-UI-01; each store is owned by one sub-element and accessed through ports. The views currently contain no modeled nodes/flows and are not design evidence.

Failure modes currently identified for realized implementation boundaries:

| FM ID | Interface/output | Failure | Test |
|---|---|---|---|
| FM-SP-RP-01 | Recent-store save | List write fails or file is unavailable | ST-SP-05 and/or dedicated fail test; unresolved output-effect contract |
| FM-SP-WORKSPACE-01 | Workspace metadata save | Metadata/component write fails after model output | No recency entry; status/report contract TBD |
| FM-SP-WORKSPACE-02 | Workspace open | `.uveproject.json` incomplete or main model missing | Open must report failure; UI effect TBD |

No additional UC/UI failure modes are claimed. Each approved mode needs a safety-contract entry and dedicated fail test before design/safety closure.

### SW/HW allocation

The present realization is software-only in the implementation evidence:

- SUB-SP-UI-01 → WinUI/XAML and MainWindow handlers.
- SUB-SP-MAIN-SAVE-01 → `MainWindow::SaveModel` and `CreateProjectFiles`.
- SUB-SP-WORKSPACE-01 → `ProjectWorkspace.cpp/.h`.
- SUB-SP-RECENT-01 → `RecentProjects.cpp/.h`.

Hardware allocation is none and is not inferred. Host OS/local filesystem/environment capabilities are external assumptions, not an allocated hardware design.

### Reuse and integration gates

No reuse candidate was supplied. Standard C++/Win32/WinUI APIs are implementation dependencies, not safety-qualified reuse claims. Future reuse requires source/version, interface/requirement fit, safety capability, qualification evidence and fit-check test.

Gates:

- UC/contract review gate: open.
- RED-to-GREEN realization gate: module RED/GREEN evidence exists as recorded; UC/UI RED remains open.
- Integration gate: Debug x64 app build and focused module suite pass; app-level UI/system integration not executed.
- System-test gate: open.
- Refactor/rerun gate: rerun current suite after refactor/changes; no refactor evidence beyond passing suite.
- Review/safety/integration gate: open.

## 6. RED evidence and development plan

No implementation change should be inferred from a missing RED run.

Recorded RED:

- Initial test-first build was unexecutable because the test target referenced newly required `RecentProjects.cpp`/`ProjectWorkspace.cpp` sources that did not yet exist. This is a build/setup RED, not a demonstrated application behavior failure.
- During realization, `RecentProjectsKeepFiveAndMoveDuplicatesToFront` demonstrated a persistence round-trip failure and passed after loader ordering was corrected. Record result as implementation RED/GREEN evidence only.

There is no execution record for a UC failing then passing. ST-SP-01/02/06 remain planned or unexecutable.

Intermediate/final parts:

| Part | Owner | Output | Status/dependency |
|---|---|---|---|
| IP-SP-01 UC/contract review | TBD | Approved UC baseline, interface types/directions, empty-state semantics, menu trigger, postconditions/failure contracts | Draft; DEP-SP-01 open |
| IP-SP-02 requirement/refinement | TBD | Canonical requirement usages, initial ELEM-SP-01 scope element, interface requirements, failure modes, views and realization tests | Initial model artifacts and parser tests exist; contract/refinement review remains open and depends on IP-SP-01 |
| IP-SP-03 realization evidence | TBD | Compatible SW interfaces, app integration, realization GREEN and system-test evidence | Module evidence exists; UI evidence open |
| FP-SP-01 scoped assessment/release gate | TBD | Versioned evidence, review, safety/integration gates and change-impact disposition | Not started; missing evidence is a gap |

Dependencies are contract-based:

| Dependency | Producer → consumer | Required data/contract | Readiness |
|---|---|---|---|
| DEP-SP-01 | IP-SP-01 → IP-SP-02 | Reviewed UC, types/directions, menu trigger, empty-state and postconditions | Named reviewer decision or explicit deferral |
| DEP-SP-02 | IP-SP-02 → FM/test work | Approved output ports and each failure mode | Dedicated fail test/oracle for every mode |
| DEP-SP-03 | IP-SP-02 → refinement | Baseline requirement/interface revisions | Reviewer accepts contract baseline |
| DEP-SP-04 | Refinement/reuse fit → allocation | Compatible interfaces, store ownership and reviewed realization tests | Allocated SW receives actual data/contracts |
| DEP-SP-05 | Implementation/integration → system gate | Versioned build, integration data, test configuration/results | Required UI/system evidence and review |

## 7. Safety obligations

No S/E/C values or ASIL are assigned. “Unassessed” is not QM or neither.

For FM-SP-RP-01, FM-SP-WORKSPACE-01 and FM-SP-WORKSPACE-02:

- Hazardous-event analysis: not performed.
- Severity (S): unassessed.
- Exposure (E): unassessed.
- Controllability (C): unassessed.
- ASIL: unassessed.
- Safety goal: none derived.
- Safe state: none derived.
- FTTI: none derived.
- FSR/TSR: none derived.
- Environmental assumptions: none assessed.
- Allocation: none assessed.
- Dependent-failure analysis: none performed.
- Freedom from interference: none assessed.
- Independent review: needed only after a safety impact/ASIL decision; cannot be inferred from this package.

Classify each requirement separately:

| Requirement | Safety-impact classification | Safety mechanism specified | Assessed safety level |
|---|---|---|---|
| UR-SP-PM-01 | Unassessed | TBD | Unassessed |
| UR-SP-PM-02 | Unassessed | TBD | Unassessed |
| UR-SP-PM-03 | Unassessed | TBD | Unassessed |
| UR-SP-PM-04 | Unassessed | TBD | Unassessed |
| UR-SP-PM-05 | Unassessed | TBD | Unassessed |
| UR-SP-PM-06 | Unassessed | TBD | Unassessed |
| UR-SP-PM-07 | Unassessed | TBD | Unassessed |
| UR-SP-PM-08 | Unassessed | TBD | Unassessed |

No reused component safety capability or qualification evidence is claimed.

## 8. UF-scoped ASPICE evidence assessment

Scope: UC-SP-01 and UF-SP-01 only. Project-wide capability is not assessed.

| Field | Record |
|---|---|
| PAM/version/project tailoring | TBD; confirm before applicability judgment |
| Candidate practices | SYS.1, SYS.2, SYS.3, SYS.4, SYS.5, SUP.1, SUP.8, SUP.9, SUP.10 and MAN.3 require applicability rationale; no inclusion/exclusion decision is claimed |
| Evidence | 56/56 focused `SysMLModelTests` passed; app `UveSysML2.vcxproj` Debug x64 build passed; the repository requirements fixture, project imports, requirement IDs/text, and application scope element are covered; no app UI/system test or UC review evidence |
| Reviewer/date/decision | TBD/TBD/Not assessed |
| Shared dependencies | DEP-SP-01–05; readiness is draft/open |
| Gaps | UC baseline, per-output failure modes, UI/system evidence, allocation views, reuse, safety analysis, review and configuration/evidence versions |

This assessment does not claim Automotive SPICE conformance or completeness. Missing evidence is a gap, not pass evidence.

## 9. Bidirectional traceability and change impact

Every record carries UF-SP-01, object ID/type/revision/status, source/target IDs and relationship kind, evidence location/revision/result, owner/reviewer/decision/date, change origin, impacted objects and disposition.

| Source | Forward relationship | Required reverse/evidence |
|---|---|---|
| NEED-SP-01 | trace → UC-SP-01 | UC and source text identify need; source revision retained |
| UC-SP-01 | derive → `UR-SP-PM-01`–`UR-SP-PM-08` | The requirements file preserves the user-confirmed text; review and UC-level verification remain open. |
| `UR-SP-PM-01`–`UR-SP-PM-08` | typed by `ProjectManagementRequirement`; subject → `structure::UveSysML2Application` | Each usage explicitly names the application part definition as its test subject; project-entrypoint tests verify the imported target is visible. This does not claim satisfaction or verification. |
| `ProjectManagementRequirement` | reusable type for the eight requirement usages | The generic definition has no shared subject; each project requirement declares its own subject so the target is explicit at usage level. |
| SysML verification cases | none modeled | No SysML verification case or `verify` relationship exists. Existing C++ tests are separate module evidence, not SysML verification declarations. |
| UF-SP-01 | carried by ELEM-SP-01 | `action def SelectProject` is owned by the application part definition. `ELEM-SP-01` is the toolkit mapping; the app model does not serialize that toolkit ID. |
| `.sysml/project.sysml` | private imports → `requirements.sysml`, `structure.sysml`, `ViewsAndViewpoints.sysml` | `ProjectEntryPointResolvesRequirementsAndSystemElement` verifies same-directory resolution and source ownership; companion definitions are from `ViewpointRules.cpp`, and import is not containment. |
| `UR-SP-PM-02` / `UR-SP-PM-08` | trace → ST-SP-07 | Module tests exercise directory rejection and no-overwrite creation; UI/system error and no-recents behavior remain unverified. |
| `UR-SP-PM-04` | trace → RT-SP-IMPORT-01/02/03/04 | Module tests exercise same-directory imports and owner-routed edits; Option A's generated file layout and multi-file save atomicity remain gaps. |
| `UR-SP-PM-05` / `UR-SP-PM-06` | trace → ST-SP-03 | Recent-list module evidence exists; successful existing-open recency and UI behavior remain gaps. |
| PORT-SP-OUT-01 | output FM set → safety contract | Approved mode links back to port/requirement/test |
| STORE-SP-WORKSPACE-01 | managed by SUB-SP-WORKSPACE-01 | Store and sub-element links record access-through-port rule |
| STORE-SP-RECENT-01 | managed by SUB-SP-RECENT-01 | Store and sub-element links record access-through-port rule |
| SUB-SP-UI-01 / SUB-SP-MAIN-SAVE-01 / SUB-SP-WORKSPACE-01 / SUB-SP-RECENT-01 | future satisfaction candidates | No SysML `satisfy` relation is modeled; reviewed design and requirement-level evidence are still needed. |
| ST-SP-03/ST-SP-04/ST-SP-07/RT-SP-IMPORT-01/02/03/04/RT-SP-REQ-01/RT-SP-ARCH-01 | module verification evidence | Focused Debug x64 test run: 56/56 passed; these tests verify module/model behavior, not UC completion or requirement conformance. No revision-bound log or independent review retained. |
| ST-SP-01/ST-SP-02/ST-SP-05/ST-SP-06 | planned verify | Baseline, oracle, result and evidence location required before verification claim |
| Allocation/review/safety/assessment records | trace to affected requirement/design/test/dependency | Bidirectional links and change-impact disposition required |

Change-impact fields: old/new object revision, originating need/change, all forward/reverse links affected, UC/requirements/ports/stores/FM/safety/design/allocation/tests/results/reviews impacted, reruns required, owner, reviewer decision and disposition.

A checker establishes only modeled link presence it can actually inspect. It cannot prove adequacy, test sufficiency, safety, ASPICE evidence adequacy or conformance.

## 10. Development-step evidence map

These are UF-SP-01 step IDs, not approved SysML relationships. Diagram links are navigation to illustrations of current source, not proof that a step or gate is complete. Source links refer to the current working tree; the realization files are uncommitted, so the repository HEAD does **not** identify their tested content. The latest focused suite passed 56/56 and the Debug x64 app build passed; no durable, revision-bound result logs are linked here.

| Step | Evidence source | Diagram/artifact | Status | Open gap |
|---|---|---|---|---|
| DS-01 — UC and scope review | [Need and UC](#1-need-uc-review-and-solution-independent-scope), `NEED-SP-01`, `UC-SP-01`, `FEAT-SP-01`, `SFG-SP-01` | [Activity](diagrams/UF-SP-01-activity.md), [structure](diagrams/UF-SP-01-module-structure.md) illustrate current realization only | Draft; UC not baselined or independently reviewed | Meaning of available/empty, postconditions and activation need decisions. |
| DS-02 — system tests and RED | [Test plan](#4-test-first-system-and-realization-tests), [RED record](#6-red-evidence-and-development-plan), `ST-SP-01`, `ST-SP-02` | [Activity](diagrams/UF-SP-01-activity.md) supplies candidate flows, not a test oracle | System tests planned; initial missing-source build was unexecutable, not behavioral RED | Baseline oracles, per-mode tests, review and executed system RED/GREEN evidence. |
| DS-03 — functional scope and interfaces | [Functional scope](#2-functional-scope-ports-and-stores), [canonical requirements and scope element](#3-canonical-sysml-v2-requirements-and-scope-element), `UR-SP-PM-01`–`UR-SP-PM-08` | [Structure](diagrams/UF-SP-01-module-structure.md) shows observed implementation interfaces; [activity](diagrams/UF-SP-01-activity.md) shows UI entry points | Initial system scope model exists; interface baseline remains draft | Types, directions and contracts for unresolved UC behavior; project store ownership needs design review. |
| DS-04 — initial architecture and refinement | [Scope element and model links](#3-canonical-sysml-v2-requirements-and-scope-element), [refinement and failure modes](#5-refinement-views-and-implementation-allocation) | [project entry point](../../.sysml/project.sysml), [structure model](../../.sysml/structure.sysml), [requirements](../../.sysml/requirements.sysml), [activity](diagrams/UF-SP-01-activity.md), [structure diagram](diagrams/UF-SP-01-module-structure.md), [views companion](ViewsAndViewpoints.sysml) | Initial ELEM-SP-01 model and parser integration tests exist; no architecture review | No decomposition, ports, stores, safety analysis, internal-block/activity validation or independent SysML semantic validation. |
| DS-05 — allocation, realization tests and implementation | [SW allocation](#swhw-allocation), [test implementations](../../tests/SysMLModelTests.cpp) `RecentProjectsKeepFiveAndMoveDuplicatesToFront`, `ProjectWorkspaceCreatesCompatibleFilesAndMetadata`, `ProjectManagementRequirementsAreExposedFromSysMLFixture`, `ProjectEntryPointResolvesRequirementsAndSystemElement` | [Structure](diagrams/UF-SP-01-module-structure.md); [activity](diagrams/UF-SP-01-activity.md) | Software realization implemented; focused Debug x64 suite passed 56/56 | Independent test review, revision-bound run evidence, requirement satisfaction review and multi-file partial-write test. |
| DS-06 — integration and system verification | [Integration gates](#reuse-and-integration-gates), [test target](../../tests/CMakeLists.txt), [application project](../../UveSysML2.vcxproj) | [Activity](diagrams/UF-SP-01-activity.md), [structure](diagrams/UF-SP-01-module-structure.md), [project model](../../.sysml/project.sysml) | Debug x64 app build and focused suite passed; project-model import integration covered; system gate remains open | No UI execution evidence for initial-view New/Open, dialogs, status/error paths or recent-item activation; available/favorite view contract unresolved; revision-bound results and independent SysML validation absent. |
| DS-07 — safety and evidence assessment | [Safety obligations](#7-safety-obligations), [UF assessment](#8-uf-scoped-aspice-evidence-assessment), `FM-SP-RP-01`, `FM-SP-WORKSPACE-01/02` | [Activity](diagrams/UF-SP-01-activity.md) and [structure](diagrams/UF-SP-01-module-structure.md) provide context only | Unassessed; no conformance decision | Hazard analysis, S/E/C, ASIL applicability, safety contract and independent review as applicable; PAM version/practice decisions. |
| DS-08 — bidirectional traceability | [Traceability and change impact](#9-bidirectional-traceability-and-change-impact), [diagram index](diagrams/README.md), [canonical requirements](../../.sysml/requirements.sysml) | [Activity](diagrams/UF-SP-01-activity.md), [structure](diagrams/UF-SP-01-module-structure.md) link back to this table | Draft navigation and typed requirement subject/import links; no satisfaction claim | Complete versioned forward/reverse relationships, result/review evidence and change-impact dispositions. |

Change impact for this documentation update: `DS-01`–`DS-08` now link the canonical project requirements, project entry point, application scope element, tests, interfaces, design, allocation, safety and assessment records. The project imports are verified by the repository model test; subject/type is scope traceability, not satisfaction evidence. Review of affected source-derived views and SysML semantics remains open. Owner/reviewer/decision: TBD.
