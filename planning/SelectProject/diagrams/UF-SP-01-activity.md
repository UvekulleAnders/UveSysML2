# UF-SP-01 activity — implemented project selection sequences

This diagram uses actual repository function names and evidence-grounded branch labels. It is not a claim that the UC or UI is fully reviewed or safety-assessed.

**Development-step links:** [DS-01–DS-08 evidence and gaps](../SelectProject-Plan.md#10-development-step-evidence-map). This source-derived activity informs DS-01/02/03/04/05/06 and provides context, not verification, for DS-07/08. Source functions and line references are listed below.

## UF-SP-01 activity: control and information

Solid arrows are control flow; dashed, **data:**-labelled arrows connect actions to typed information objects or artifacts. They depict data dependencies, not extra calls, scheduling, or approved SysML object flows. Rounded nodes are values, objects or artifacts. Each focused view expands the overview; this is a source-derived view, not an execution trace.

### Selection overview

```mermaid
flowchart TD
    A["MainWindow constructor"] --> B["RecentProjects::Load"]
    B --> C["RefreshProjectSelectionView"]
    C -->|"if model path empty"| D["ProjectSelectionView"]
    D -->|"New"| E["OnInitialViewNewClicked"]
    D -->|"Open existing"| F["OnInitialViewOpenClicked"]
    D -->|"Recent item"| G["OnRecentProjectClicked"]
    E --> H["ShowNewDialog(true)"]
    F --> I["OnOpenClicked"]
    G --> J["OpenProject"]
    REC(["Items(): std::vector&lt;uve::RecentProject&gt; const&amp;"])
    TAG(["Tag: boxed location<br/>IInspectable / hstring"])
    PATH(["std::filesystem::path"])
    B -.->|"data: loaded entries"| REC
    REC -.->|"data: Items/load state"| C
    C -.->|"data: location boxed"| TAG
    TAG -.->|"data: sender Tag"| G
    G -.->|"data: unboxed location"| PATH
    PATH -.->|"data: selectedPath"| J
```

### Create project

```mermaid
flowchart TD
    A["OnInitialViewNewClicked"] --> B["ShowNewDialog(true)"]
    MENU["File menu OnNewClicked"] --> C["ShowNewDialog(false)"]
    B -->|"default: model project"| D["Select Model project"]
    C -->|"default: blank SysML file"| E["Select blank SysML file"]
    D -->|"Create"| F["ChooseProjectDirectory"]
    E -->|"Create"| G["CreateProjectFiles empty path"]
    G --> BLANK["New blank model; choose Save As later"]
    F -->|"picker failure"| PICKERFAIL["SetStatus; return"]
    F -->|"cancel"| STOP["Return"]
    F -->|"directory chosen"| H["Main SysML filename dialog"]
    H -->|"cancel"| STOP
    H -->|"invalid name/extension"| NAMEFAIL["SetStatus; return"]
    H -->|"accepted .sysml filename"| I["CreateProjectFiles path"]
    I --> J["CreateNewProjectWorkspace"]
    J -->|"destination/create failure"| FAIL["SetStatus and return"]
    J -->|"files created"| K["loadedModel.Open main .sysml"]
    K -->|"parse/import failure"| FAIL
    K -->|"success"| L["loadedViewsModel.Open ViewsAndViewpoints.sysml"]
    L -->|"failure"| FAIL
    L -->|"success"| M["ViewLayout::Load"]
    M -->|"failure"| FAIL
    M --> N["Assign loaded model, views and layout"]
    N --> O["RememberRecentProject"]
    O --> P["RenderModel"]
    O -->|"if recent save succeeded"| Q["SetStatus created"]
    FILES(["Project directory files:<br/>main .sysml, Structure.sysml,<br/>ViewsAndViewpoints.sysml,<br/>layout JSON, .uveproject.json"])
    IMPORTS(["private import ViewsAndViewpoints::*;<br/>private import Structure::*;"])
    PATH(["std::filesystem::path"])
    NAME(["project name: std::wstring"])
    F -.->|"data: selected directory"| PATH
    H -.->|"data: filename stem"| NAME
    PATH -.->|"data: chosen directory and main path"| I
    NAME -.->|"data: metadata name"| J
    J -.->|"data: exclusive-created files"| FILES
    FILES -.->|"data: source files contain"| IMPORTS
    FILES -.->|"data: main model path"| K
    FILES -.->|"data: views companion path"| L
    K -.->|"data: loaded project and imported elements"| N
    L -.->|"data: loaded views and imported structure"| N
    FILES -.->|"data: layout sidecar path"| M
```

Initial-view New selects “Model project” by default; File > New still defaults to a blank SysML file. The project filename must use `.sysml` (case-insensitive; normalized to lowercase); picker and validation errors are presented in the status bar. `CreateNewProjectWorkspace` validates a new or empty destination, clears its output path on entry, creates the main, structure, views, layout and metadata files exclusively, and removes files it created if a creation step fails. It reports whether a destination could not be inspected/created or was nonempty. `SysMLModel::Open` resolves the project-specific same-directory imports recursively. If model/views/layout loading fails after workspace creation, the files remain but the recent list is not updated. Blank-file creation is in memory only.

### Open existing or recent

```mermaid
flowchart TD
    A["OnInitialViewOpenClicked / OnOpenClicked"] --> B["ChooseOpenPath"]
    B -->|"cancel"| STOP["Return"]
    B -->|"picker error"| PICKERFAIL["SetStatus; return"]
    B -->|"selected"| C["OpenProject"]
    REC["OnRecentProjectClicked"] --> C
    C -->|"metadata file"| D["ProjectWorkspaceMetadata::Load"]
    D -->|"failure"| STOP
    D -->|"success"| E["MainModelPath"]
    E --> F["SysMLModel::Open"]
    C -->|"other selected path"| F
    F -->|"failure"| STOP
    F -->|"success"| G["companion Open or Save"]
    G -->|"failure"| STOP
    G -->|"success"| H["ViewLayout::Load"]
    H -->|"success or layout failure"| I["RenderModel"]
    I --> J["RefreshProjectSelectionView"]
    PATH(["selectedPath / path:<br/>std::filesystem::path"])
    META(["metadata:<br/>uve::ProjectWorkspaceMetadata"])
    B -.->|"data: selected output path"| PATH
    REC -.->|"data: unboxed Tag as path"| PATH
    PATH -.->|"data: selectedPath"| C
    D -.->|"data: populated metadata"| META
    META -.->|"data: mainModel field"| E
    E -.->|"data: resolved main model path"| PATH
    PATH -.->|"data: model path"| F
```

On layout-load failure, `OpenProject` records a status but continues to render the opened model; missing companion files can be created during open.

Open existing remains file-based and reads an existing populated workspace. The directory-empty/createability guard applies to the destination for New; applying it to existing Open would reject ordinary saved projects and remains an unresolved interpretation of the user's wording.

### Save project

```mermaid
flowchart TD
    A["OnSaveClicked / OnSaveAsClicked"] --> B["SaveModel"]
    B -->|"Save As or empty path"| C["ChooseSavePath"]
    C -->|"cancel"| STOP["Return false"]
    C -->|"selected"| D["m_model.Save"]
    B -->|"existing path"| D
    D -->|"success"| E["m_viewsModel.Save"]
    E -->|"success"| F["ViewLayout::Save"]
    F -->|"success"| G["ProjectWorkspaceMetadata::Save"]
    G -->|"success"| H["RememberRecentProject"]
    D -->|"failure"| FAIL["SetStatus; return false"]
    E -->|"failure"| FAIL
    F -->|"failure"| FAIL
    G -->|"failure"| FAIL
    PATH(["path: std::filesystem::path"])
    MODEL(["m_model / m_viewsModel:<br/>uve::SysMLModel"])
    LAYOUT(["m_layout: uve::ViewLayout"])
    META(["metadata: uve::ProjectWorkspaceMetadata"])
    RESULT(["bool result;<br/>std::wstring&amp; error"])
    C -.->|"data: output path"| PATH
    PATH -.->|"data: path / parent / stem"| G
    MODEL -.->|"data: stored source"| D
    MODEL -.->|"data: companion source"| E
    LAYOUT -.->|"data: active view and positions"| F
    G -.->|"data: populated fields"| META
    D -.->|"data: return and error"| RESULT
    E -.->|"data: return and error"| RESULT
    F -.->|"data: return and error"| RESULT
    G -.->|"data: return and error"| RESULT
```

The shared `RESULT` node denotes common **types**, not a shared result object. `SysMLModel::Save` writes main/companion UTF-8 source; `ViewLayout::Save` writes the JSON layout `activeView`/`views`; `ProjectWorkspaceMetadata::Save` writes `.uveproject.json` with `name`/`mainModel`/`viewCompanion`/`layout`. Partial writes can remain on failure.

### Recent-project update and presentation

```mermaid
flowchart TD
    A["RememberRecentProject"] --> B["Copy m_recentProjects and call RecentProjects::Add"]
    B --> C["RecentProjects::Save"]
    C -->|"failure; keep previous list"| D["SetStatus"]
    C -->|"success"| COMMIT["Assign updatedProjects to m_recentProjects"]
    COMMIT --> E["RefreshProjectSelectionView"]
    E --> F["RefreshRecentProjectsMenu"]
    PATH(["path: std::filesystem::path"])
    NAME(["path.stem().wstring():<br/>std::wstring"])
    ITEMS(["Items(): std::vector&lt;uve::RecentProject&gt; const&amp;"])
    UPDATED(["updatedProjects: uve::RecentProjects"])
    FILE(["recent-projects.json:<br/>JSON file artifact"])
    RESULT(["bool result;<br/>std::wstring&amp; error"])
    PATH -.->|"data: location"| B
    PATH -.->|"data: stem converted to name"| NAME
    NAME -.->|"data: name"| B
    B -.->|"data: updated in-memory copy"| UPDATED
    UPDATED -.->|"data: entries serialized"| C
    C -.->|"data: name/location list JSON"| FILE
    C -.->|"data: return and error"| RESULT
    ITEMS -.->|"data: Items/load state after assignment"| E
    ITEMS -.->|"data: Items/load state"| F
```

`RememberRecentProject` stages the updated list in a copy and replaces the in-memory list only after persistence succeeds. It returns `bool`; callers keep its failure status instead of reporting overall success.

### Type and interface mapping

The [module structure](UF-SP-01-module-structure.md) uses proposed documentation-level ports typed by `ISelectionEvents` and `ISelectionPresentation`, not declared SysML ports, C++ interfaces or a `ProjectSelectionAction` type. `PORT-SP-IN-01` and `PORT-SP-OUT-01` are draft planning IDs; their exact formal mapping and complete contracts remain **TBD**. XAML click handlers use `IInspectable` and `RoutedEventArgs`; recent buttons/menu items box a location string in `Tag` and `OnRecentProjectClicked` unboxes `hstring`.

| Information / suggested name | Actual repository type or value | Structure label / boundary |
|---|---|---|
| Project location | `std::filesystem::path` (`path`/`selectedPath`); recent UI `Tag` contains a boxed location string | `ISelectionEvents`, `IModelAccess`, `IRecentAccess` |
| Project name | `std::wstring` (`path.stem().wstring()` for `RememberRecentProject`) | `IMetadataAccess`, `IRecentAccess`; no distinct `ProjectName` type |
| Workspace metadata | `uve::ProjectWorkspaceMetadata`; `name`, `mainModel`, `viewCompanion`, `layout` are `std::wstring`, `version` is `int` | `IMetadataAccess`, `IMetadataFile` |
| Project model source | `uve::SysMLModel` objects `m_model` and `m_viewsModel` hold `std::wstring m_source`; `Save` writes encoded bytes | `IModelAccess`, `ISysMLFile`; no `SysMLProjectData` type |
| View layout | `uve::ViewLayout` (`m_layout`), including active view and positions | `ILayoutAccess`, `ILayoutFile`; no `ViewLayoutData` type |
| Recent project entry | `uve::RecentProject` has `std::wstring name` and `std::filesystem::path location`; `Items()` returns `std::vector<RecentProject> const&` | `IRecentAccess`, `IRecentFile`; no `RecentProjectEntry` type |
| Persistence result | `bool` return plus `std::wstring& error` output for model, layout, metadata and recent-list `Save`/`Load` APIs | `IModelAccess`, `ILayoutAccess`, `IMetadataAccess`, `IRecentAccess`; no `PersistenceResult` type. `RememberRecentProject` returns `bool`. |

The shared `RESULT` node denotes the same **types**, not one shared result object. In particular, a successful project-file save and a recent-list persistence result are separate. File artifacts are not C++ element types. No output is claimed to travel over a formal port that the source does not define.

## Persisted effects and failure boundaries

- Successful New workspace creation writes the main `<name>.sysml`, `Structure.sysml`, `ViewsAndViewpoints.sysml`, matching `<name>.uveviews.json`, and `.uveproject.json`. The main model imports the views file; that file imports the structure file using the project-specific same-directory convention.
- `RememberRecentProject` runs only after workspace creation and subsequent main/views/layout loading have succeeded.
- `RecentProjects::Add` removes the same location case-insensitively, inserts it first, and truncates to five entries.
- `RecentProjects::Save` writes name/location entries under LocalAppData, with a temporary-directory fallback if its default-path lookup fails.
- Open from a `.uveproject.json` loads metadata and resolves the main `.sysml`; open from a `.sysml` uses the selected file directly.
- A blank SysML file is created in memory without a project workspace; `Save As` through `SaveModel` later chooses a file path.
- Cancelled dialogs return without beginning project creation. Workspace creation failures roll back files created by the helper; a newly created directory is removed when possible. A later model/views/layout load failure leaves the completed files in place but does not add recents. Existing-project multi-file saves are not transactional: a later imported-file or main-file failure may follow earlier successful writes and is reported explicitly. A recent-list save failure leaves the previous in-memory list unchanged and is not overwritten by a success status.

## Evidence and function sources

| Function or branch | Source |
|---|---|
| `MainWindow::OnNewClicked`, `ShowNewDialog`, project-folder/file choices, cancel and filename validation | [MainWindow.xaml.cpp](../../../MainWindow.xaml.cpp) lines 469-558 |
| `MainWindow::CreateProjectFiles`, workspace creation and loading before recency update | [MainWindow.xaml.cpp](../../../MainWindow.xaml.cpp) lines 559-615 |
| `CreateNewProjectWorkspace`, destination validation, linked SysML files and rollback | [ProjectWorkspace.cpp](../../../ProjectWorkspace.cpp) lines 188-313 |
| `platform::CreateNewFile`, exclusive file creation | [SysMLWindowsServices.cpp](../../../SysMLWindowsServices.cpp) lines 137-181 |
| Same-directory import loading and owner-aware multi-file save | [SysMLWindowsServices.cpp](../../../SysMLWindowsServices.cpp) lines 186-346 |
| `MainWindow::OnOpenClicked`, file picker and `MainWindow::OpenProject` | [MainWindow.xaml.cpp](../../../MainWindow.xaml.cpp) lines 176-244 and 818-953 |
| `MainWindow::SaveModel` and successful-save-only recency update | [MainWindow.xaml.cpp](../../../MainWindow.xaml.cpp) lines 1108-1159 |
| `MainWindow::RememberRecentProject`, initial view and menu refresh | [MainWindow.xaml.cpp](../../../MainWindow.xaml.cpp) lines 303-359 |
| Initial New/Open/recent XAML controls | [MainWindow.xaml](../../../MainWindow.xaml) lines 86-96 |
| File menu New/Open/Recent/Save controls | [MainWindow.xaml](../../../MainWindow.xaml) lines 19-25 |
| `RecentProjects::DefaultPath`, `Add`, `Load`, `Save` | [RecentProjects.cpp](../../../RecentProjects.cpp) lines 108-180 |
| `ProjectWorkspaceMetadata::MetadataPath`, `Save`, `Load`, `MainModelPath` | [ProjectWorkspace.cpp](../../../ProjectWorkspace.cpp) lines 92-158 |
| `RecentProject` fields and `RecentProjects::Items` result type | [RecentProjects.h](../../../RecentProjects.h) lines 8-24 |
| Metadata fields, save/load result and output error types | [ProjectWorkspace.h](../../../ProjectWorkspace.h) lines 7-22 |
| Model source/path and `Open`/`Save` types | [SysMLModel.h](../../../SysMLModel.h) lines 79-88 and 105-122; [SysMLWindowsServices.cpp](../../../SysMLWindowsServices.cpp) lines 54-100 |
| Layout data and save/load types | [ViewLayout.h](../../../ViewLayout.h) lines 10-34; [ViewLayout.cpp](../../../ViewLayout.cpp) lines 51-61 and 128-183 |
| Click handlers, display values and boxed recent location | [MainWindow.xaml.cpp](../../../MainWindow.xaml.cpp) lines 269-337; [MainWindow.xaml.h](../../../MainWindow.xaml.h) lines 16-19 and 44-45 |
| `RecentProjectsKeepFiveAndMoveDuplicatesToFront` realization test | [SysMLModelTests.cpp](../../../tests/SysMLModelTests.cpp) lines 441-475 |
| `ProjectWorkspaceCreatesCompatibleFilesAndMetadata` realization test | [SysMLModelTests.cpp](../../../tests/SysMLModelTests.cpp) lines 477-495 |

The links are relative to this diagram file's directory and resolve to the repository sources. Line numbers reflect the current inspected source; they are change-sensitive and should be refreshed when lines move.
