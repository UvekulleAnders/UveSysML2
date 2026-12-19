# UF-SP-01 module structure

These source-derived views show project selection, creation, open/save, workspace files and recent-project persistence. **Boxes inside elements are proposed documentation-level ports**: `port : interface` uses the requested interface-typed port convention, not a claim about SysML v2 syntax or a declaration in C++. A labelled arrow runs **from a sending port to a receiving port**; reverse arrows represent distinct returned information, not an assertion of a new API. Contract names below are documentation labels, not C++ types. The diagrams summarize observed calls and data, not timing, transactionality or complete interface specifications.

**Development-step links:** [DS-01–DS-08 evidence and gaps](../SelectProject-Plan.md#10-development-step-evidence-map). The [activity diagram](UF-SP-01-activity.md) describes the corresponding control sequences and typed data objects. The source references and contract table below connect the views to the implementation.

## Module structure

### Selection and presentation

```mermaid
flowchart LR
    subgraph UI["MainWindow.xaml and generated controls"]
        UIE["uiEvents : ISelectionEvents"]
        UIP["uiPresentation : ISelectionPresentation"]
    end
    subgraph MW["MainWindow — orchestration"]
        MWE["selectionEvents : ISelectionEvents"]
        MWP["selectionPresentation : ISelectionPresentation"]
        MWR["recentAccess : IRecentAccess"]
    end
    subgraph RP["uve::RecentProjects"]
        RPA["clientAccess : IRecentAccess"]
    end
    UIE -->|"click: IInspectable, RoutedEventArgs; recent Tag"| MWE
    MWP -->|"name, location, visibility"| UIP
    MWR -->|"Add: wstring name, filesystem::path location"| RPA
    RPA -->|"Items: vector of RecentProject const ref"| MWR
```

`MainWindow` builds recent-item controls and sets their `Tag`; the recent click handler unboxes its location. Dialog choices for create/open/save are additional interaction with Windows dialogs, not a declared `ProjectSelectionAction` type. `PORT-SP-IN-01` and `PORT-SP-OUT-01` in the plan are broader user-facing functional ports; their formal mapping to these proposed implementation ports and their complete contracts remain **TBD**.

### Model and companion files

```mermaid
flowchart LR
    subgraph MW["MainWindow"]
        MWM["modelAccess : IModelAccess"]
        MWV["viewpointAccess : IViewpointRules"]
    end
    subgraph MODEL["uve::SysMLModel — m_model and m_viewsModel"]
        MA["clientAccess : IModelAccess"]
        MF["fileAccess : ISysMLFile"]
        MV["viewpointLibrary : IViewpointLibrary"]
    end
    subgraph RULES["ViewpointRules"]
        VR["rules : IViewpointRules"]
        VL["library : IViewpointLibrary"]
    end
    subgraph MAIN["Main .sysml file"]
        MAINP["file : ISysMLFile"]
    end
    subgraph COMP["ViewsAndViewpoints.sysml"]
        COMPP["file : ISysMLFile"]
    end
    MWM -->|"NewModel, Open/Save path"| MA
    MA -->|"bool, error; model state via accessors"| MWM
    MF -->|"Save: UTF-8 bytes"| MAINP
    MAINP -->|"Open: UTF-8 bytes"| MF
    MF -->|"Save: UTF-8 bytes"| COMPP
    COMPP -->|"Open: UTF-8 bytes"| MF
    VR -->|"BuiltinViewpoints: vector of ViewpointRules const ref"| MWV
    VL -->|"ViewpointLibrary: wstring const ref"| MV
```

`SysMLModel::Open`/`Save`, implemented in `SysMLWindowsServices.cpp`, read/write the two files through separate `SysMLModel` objects. `ViewpointLibrary()` is consumed by model operations including `AddView`; it is not itself a file writer. The contract shown is a boundary summary, not a claim that `NewModel` returns a `bool`.

### Workspace metadata and view layout

```mermaid
flowchart LR
    subgraph MW["MainWindow"]
        MWM["metadataAccess : IMetadataAccess"]
        MWL["layoutAccess : ILayoutAccess"]
    end
    subgraph META["uve::ProjectWorkspaceMetadata — local object"]
        MEA["clientAccess : IMetadataAccess"]
        MEF["fileAccess : IMetadataFile"]
    end
    subgraph LAYOUT["uve::ViewLayout — m_layout"]
        LA["clientAccess : ILayoutAccess"]
        LF["fileAccess : ILayoutFile"]
    end
    subgraph METAFILE[".uveproject.json"]
        MFP["file : IMetadataFile"]
    end
    subgraph LAYOUTFILE["model-name.uveviews.json"]
        LFP["file : ILayoutFile"]
    end
    MWM -->|"Save/Load directory, name, model path"| MEA
    MEA -->|"bool, error; MainModelPath: path"| MWM
    MEF -->|"Save: JSON fields"| MFP
    MFP -->|"Load: JSON fields"| MEF
    MWL -->|"Save/Load model path; legacy IDs on Load"| LA
    LA -->|"bool, error; layout accessors"| MWL
    LF -->|"Save: UTF-8 JSON layout"| LFP
    LFP -->|"Load: UTF-8 JSON layout"| LF
```

The metadata `Load` call takes a workspace directory; `Save` additionally takes project name and model path. It reads `mainModel`, `name`, `viewCompanion` and `layout`; its writer also emits `version`. The file edges describe persisted representation, not a C++ metadata-file interface.

### New workspace and linked SysML files

```mermaid
flowchart LR
    subgraph MW["MainWindow"]
        CREATE["createWorkspace : IWorkspaceCreation"]
        OPEN["openProject : IModelAccess"]
    end
    subgraph WORKSPACE["uve::CreateNewProjectWorkspace — ProjectWorkspace.cpp"]
        WPORT["workspace : IWorkspaceCreation"]
        MODELS["project / structure / views : uve::SysMLModel"]
        LOADER["SysMLModel::Open : IModelAccess"]
        LAYOUT["layout : uve::ViewLayout"]
        METADATA["metadata : uve::ProjectWorkspaceMetadata"]
    end
    subgraph PLATFORM["uve::platform"]
        FILECREATE["CreateNewFile : IExclusiveFileCreation"]
    end
    subgraph PROJECTFILE["<name>.sysml"]
        PROJECTPORT["source : ISysMLFile"]
    end
    subgraph VIEWFILE["ViewsAndViewpoints.sysml"]
        VIEWPORT["source : ISysMLFile"]
    end
    subgraph STRUCTUREFILE["Structure.sysml"]
        STRUCTUREPORT["source : ISysMLFile"]
    end
    subgraph LAYOUTFILE["<name>.uveviews.json"]
        LAYOUTPORT["layout : ILayoutFile"]
    end
    subgraph METAFILE[".uveproject.json"]
        METAPORT["metadata : IMetadataFile"]
    end
    CREATE -->|"directory, project name, main path"| WPORT
    WPORT -->|"build SysML models"| MODELS
    MODELS -->|"SaveNew: UTF-8 bytes"| FILECREATE
    LAYOUT -->|"SaveNew: JSON bytes"| FILECREATE
    METADATA -->|"SaveNew: JSON bytes"| FILECREATE
    FILECREATE -->|"CREATE_NEW; fail if path exists"| PROJECTPORT
    FILECREATE -->|"CREATE_NEW; fail if path exists"| VIEWPORT
    FILECREATE -->|"CREATE_NEW; fail if path exists"| STRUCTUREPORT
    FILECREATE -->|"CREATE_NEW; fail if path exists"| LAYOUTPORT
    FILECREATE -->|"CREATE_NEW; fail if path exists"| METAPORT
    OPEN -->|"open path"| LOADER
    PROJECTPORT -->|"read UTF-8 source"| LOADER
    VIEWPORT -->|"read UTF-8 source"| LOADER
    STRUCTUREPORT -->|"read UTF-8 source"| LOADER
    PROJECTPORT -.->|"dependency: private import ViewsAndViewpoints::*;<br/>same-directory resolution"| VIEWPORT
    VIEWPORT -.->|"dependency: private import Structure::*;<br/>same-directory resolution"| STRUCTUREPORT
```

`IWorkspaceCreation` and `IExclusiveFileCreation` are proposed documentation contracts over the named functions, not existing C++ interface types. `CreateNewProjectWorkspace` validates that the target is new or empty, creates each file exclusively, and removes only files it created if creation fails. Solid file-to-loader arrows show source reads; dashed import arrows are dependencies, not data transfers. `SysMLModel::Open` resolves each private wildcard import to `<target>.sysml` in the importing file's directory. Imported elements retain source ownership; edits route to the owning model and `SysMLModel::Save` writes imported owners before the current file. The import is the project-defined filename convention chosen by the user, not a universal SysML filename rule.

### Recent-project persistence

```mermaid
flowchart LR
    subgraph MW["MainWindow"]
        MWR["recentAccess : IRecentAccess"]
    end
    subgraph RP["uve::RecentProjects — m_recentProjects"]
        RPA["clientAccess : IRecentAccess"]
        RPF["fileAccess : IRecentFile"]
    end
    subgraph RF["recent-projects.json"]
        RFP["file : IRecentFile"]
    end
    MWR -->|"Load/Save path; Add name and location"| RPA
    RPA -->|"Load/Save: bool, error; Items: entries"| MWR
    RPF -->|"Save: JSON name and location"| RFP
    RFP -->|"Load: JSON name and location"| RPF
```

`RememberRecentProject` stages the added entry on a copy and assigns the updated list only after persistence succeeds. A save failure keeps the previous in-memory list and its status; the caller does not replace it with a success status. The file is normally under LocalAppData, with a temporary-directory fallback if its default-path lookup fails.

## Interfaces and ownership

Each proposed port is typed by the named **documentation contract**; the paired ports use the same contract. These summarize actual data on that boundary, not formal API or error-handling requirements. `bool` plus `std::wstring& error` applies to the named `Open`/`Save`/`Load` calls, not to all operations.

| Contract | Sending → receiving information; code mapping and unresolved details |
|---|---|
| `ISelectionEvents` | UI → `MainWindow`: click `IInspectable` sender and `RoutedEventArgs`; recent-item `Tag` contains boxed `hstring` location. `OnInitialViewNewClicked` opens New with Model project preselected; File > New preselects blank SysML file. `OnInitialViewOpenClicked`, `OnRecentProjectClicked`; full user-input semantics **TBD**. |
| `ISelectionPresentation` | `MainWindow` → UI: recent `std::wstring` name, location converted from `std::filesystem::path`, and control visibility in `RefreshProjectSelectionView` / `RefreshRecentProjectsMenu`. Full available/favorite and empty-state output contract **TBD**. |
| `IModelAccess` | `MainWindow` → `SysMLModel`: `NewModel()` and `Open`/`Save` with `std::filesystem::path`; `Open`/`Save` → caller: `bool`, `std::wstring& error`; accessors expose source/path and parsed model state. This is a summary of separate calls. |
| `ISysMLFile` | `SysMLModel::Save` → file and file → `SysMLModel::Open`: UTF-8 source bytes; path supplied through `IModelAccess`. Main, views and structure files use this contract; imports resolve same-directory files. |
| `IWorkspaceCreation` | `MainWindow::CreateProjectFiles` → `CreateNewProjectWorkspace`: destination `std::filesystem::path`, project name `std::wstring`, output main path and `std::wstring& error`; returns `bool`. Proposed contract over a free function, not a declared C++ interface. |
| `IExclusiveFileCreation` | `SaveNew` operations → `platform::CreateNewFile`: `std::filesystem::path`, UTF-8/JSON bytes and `std::wstring& error`; `CREATE_NEW` prevents overwrite. Proposed contract over a platform function, not a declared C++ interface. |
| `IViewpointRules` | `BuiltinViewpoints()` → `MainWindow`: `std::vector<uve::ViewpointRules> const&`. |
| `IViewpointLibrary` | `ViewpointLibrary()` → `SysMLModel`: `std::wstring const&`. |
| `IMetadataAccess` | `MainWindow` → metadata object: workspace `std::filesystem::path`, and on `Save` project `std::wstring` and main model `std::filesystem::path`. `Save`/`Load` → caller: `bool`, `std::wstring& error`; `MainModelPath` returns `std::filesystem::path`. |
| `IMetadataFile` | Metadata object → file: JSON `version`, `name`, `mainModel`, `viewCompanion`, `layout`; file → metadata object: the four string fields used by `Load`. Metadata field types are `int` and `std::wstring`; complete interchange/error contract **TBD**. |
| `ILayoutAccess` | `MainWindow` → `ViewLayout`: model `std::filesystem::path`; `Load` may also receive `std::vector<std::pair<std::wstring, std::wstring>>` legacy IDs. `Load`/`Save` → caller: `bool`, `std::wstring& error`; layout accessors include `std::wstring` active-view ID. |
| `ILayoutFile` | `ViewLayout` → file: UTF-8 JSON version, `activeView`, `views`, element IDs and positions; file → `ViewLayout`: supported versioned JSON. In memory, IDs are `std::wstring` and `uve::ElementPosition` contains `double x, y`. Complete interchange contract **TBD**. |
| `IRecentAccess` | `MainWindow` → `RecentProjects`: `Add(std::wstring const&, std::filesystem::path const&)`, or `Load`/`Save` with path; `Load`/`Save` → caller: `bool`, `std::wstring& error`; `Items()` → caller: `std::vector<uve::RecentProject> const&`. |
| `IRecentFile` | `RecentProjects` → file: JSON `version` and project `name`/`location`; file → `RecentProjects`: names and locations. In memory `uve::RecentProject` holds `std::wstring name` and `std::filesystem::path location`; complete interchange/error contract **TBD**. |

| Data store | Managing implementation element and access |
|---|---|
| Main `.sysml` | `uve::SysMLModel` in `m_model`, via `ISysMLFile` mapping to its `Open`/`Save` implementation. |
| `ViewsAndViewpoints.sysml` | `uve::SysMLModel` in `m_viewsModel`, via the same file API. Open can create a missing companion. |
| `Structure.sysml` | Imported `uve::SysMLModel`, loaded by the views model; source ownership routes edits/saves to this file. |
| `<name>.uveviews.json` | `uve::ViewLayout` in `m_layout`; `Load`/`Save` derive the sidecar path. |
| `.uveproject.json` | The local `uve::ProjectWorkspaceMetadata` object in create/save/open; `Save`/`Load` derive its path. |
| `recent-projects.json` | `uve::RecentProjects` in `m_recentProjects`; `Load`/`Save` use `DefaultPath()`. |

These are individual file managers at implementation level, not proof that the planned aggregate `STORE-SP-WORKSPACE-01` has a single implemented managing class. The plan's `SUB-SP-WORKSPACE-01` is an abstraction; mapping it and its access-through-ports rule to these C++ objects is **TBD**. The recent file corresponds to `STORE-SP-RECENT-01`; the planned `SUB-SP-RECENT-01` maps provisionally to `RecentProjects`. File boxes and their ports are abstractions over filesystem operations, not separate software modules. Partial saves can leave earlier files or a directory behind.

## Grounded source references

| Contract / ownership | Source and functions |
|---|---|
| Selection events and presentation | [MainWindow.xaml](../../../MainWindow.xaml) lines 19–25, 86–96; [MainWindow.xaml.cpp](../../../MainWindow.xaml.cpp) lines 303–378, `RefreshProjectSelectionView`, `RefreshRecentProjectsMenu`, initial-view handlers, `OnRecentProjectClicked` |
| Create/save and component ownership | [MainWindow.xaml.h](../../../MainWindow.xaml.h) lines 77–81; [MainWindow.xaml.cpp](../../../MainWindow.xaml.cpp) lines 469–615, 1108–1159, `ShowNewDialog`, `CreateProjectFiles`, `SaveModel` |
| Workspace destination, generation and rollback | [ProjectWorkspace.cpp](../../../ProjectWorkspace.cpp) lines 188–313, `CreateNewProjectWorkspace`; [ProjectWorkspace.h](../../../ProjectWorkspace.h) |
| Exclusive file creation and import resolution/owner saves | [SysMLWindowsServices.cpp](../../../SysMLWindowsServices.cpp) lines 137–346, `CreateNewFile`, `SysMLModel::Open`, `SysMLModel::Save`, `SysMLModel::SaveNew` |
| Open and metadata resolution | [MainWindow.xaml.cpp](../../../MainWindow.xaml.cpp) lines 176–244, 818–953, `ChooseOpenPath`, `OnOpenClicked`, `OpenProject` |
| Recent-list load and dialog error status | [MainWindow.xaml.cpp](../../../MainWindow.xaml.cpp) lines 256–258, 176–244, 1571–1574, recent load/picker error handlers, `SetStatus` |
| Model API and file I/O | [SysMLModel.h](../../../SysMLModel.h) lines 79–116; [SysMLWindowsServices.cpp](../../../SysMLWindowsServices.cpp) lines 12–32, 53–100, `Open`, `Save` |
| Viewpoint contracts | [ViewpointRules.h](../../../ViewpointRules.h); [ViewpointRules.cpp](../../../ViewpointRules.cpp); [MainWindow.xaml.cpp](../../../MainWindow.xaml.cpp) lines 252, 659, 674, 999; [SysMLModel.cpp](../../../SysMLModel.cpp) lines 185, 309, 336 |
| Layout API and sidecar | [ViewLayout.h](../../../ViewLayout.h) lines 10–34; [ViewLayout.cpp](../../../ViewLayout.cpp) lines 33–37, 51–197, `Load`, `Save` |
| Metadata API and file | [ProjectWorkspace.h](../../../ProjectWorkspace.h); [ProjectWorkspace.cpp](../../../ProjectWorkspace.cpp) lines 92–181, `MetadataPath`, `Save`, `SaveNew`, `Load`, `MainModelPath` |
| Recent API, store, UI data | [RecentProjects.h](../../../RecentProjects.h); [RecentProjects.cpp](../../../RecentProjects.cpp) lines 108–190, `DefaultPath`, `Add`, `Load`, `Save`, `Items`; [MainWindow.xaml.cpp](../../../MainWindow.xaml.cpp) lines 256–359 |

The diagrams and links are planning context, not verification of the full user-facing contract, app-level UI/system behavior, safety or ASPICE conformance. Line numbers are change-sensitive.
