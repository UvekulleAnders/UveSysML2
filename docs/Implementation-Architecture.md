# Implementation Architecture

## Current boundaries

`SysMLCore.vcxproj` builds the source-backed SysML model as a static library without WinUI or WinRT dependencies. It parses and edits the supported SysML subset and recognizes the built-in view definitions provided by the viewpoint library, but does not implement a full SysML v2 parser or validator. Its identity generation is supplied through `SysMLPlatform.h`; `SysMLWindowsServices.cpp` supplies the Windows GUID and UTF-8 file implementations for the existing model API. `SysMLModel::Open` and `Save` remain compatibility entry points implemented by that Windows adapter.

`Viewpoints.vcxproj` builds `ViewpointRules` as a separate static library containing the built-in SysML viewpoint definitions and application projection and editing policies, including port connections and whether dropping a part or action definition creates a usage or is unavailable. It depends only on the shared `ModelKinds.h`, not on the model implementation or UI. `SysMLCore` and the application consume it. `ModelEditCommands` applies these policies and returns model IDs and remappings without depending on UI controls. `MainWindow` handles input, hit testing, display, selection and layout. Layout and its sidecar remain application-specific and outside the model library.

The current views project existing model elements automatically. View-local instances or explicit view membership are not yet represented; adding a viewpoint rule that only places a definition in a view requires that representation first, rather than silently creating a model usage.

## Interchange and stable identity

The model's internal IDs are derived from kind and qualified name and change on rename. Newly created packages, parts and actions also have a persistent `uniqueID` GUID in source metadata; this is separate from both internal IDs and SysML v2 API IDs. Before external sharing or editable JSON sheets, design an explicit mapping between source elements and stable API element IDs. Preserve server-assigned IDs on API import and avoid assuming the metadata GUID is an API `@id`.

A properties sheet is an array of SysML v2 API JSON element resources, with each resource carrying its metamodel `@type` and `@id` plus supported standard feature values. It is not a custom JSON envelope. The sheet includes exported element identity and a baseline value set. On import, verify all IDs/types and compare each edited field against the baseline. Apply only supported, unambiguous fields through source-span edits; reject conflicts atomically and preserve unknown fields without interpreting them. API JSON belongs to the SysML v2 API version pinned in `Interoperability-Profile.md`.

## Planned WebView2 bridge

A future narrow, versioned message protocol should carry only model source, selected API resources, diagnostics, layout/view data, and user edit requests. Messages require known operation names, size limits, and input validation. Web content should be served only from local packaged files under a virtual host mapping; no arbitrary remote page should get access to the native bridge. This bridge is not implemented.

## API service layers

API client and server adapters are not implemented. Future adapters should remain outside the model parser: the API client would consume project/branch/commit and element resources, while an explicitly enabled loopback server would implement a bounded subset compatible with the selected SysML v2 API transaction contract. OSLC Core service-provider discovery and linked resource descriptions are a distinct adapter; do not claim a domain profile until one is selected.
