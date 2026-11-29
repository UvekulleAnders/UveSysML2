# Implementation Architecture

## Interchange and stable identity

The model's internal IDs are derived from kind and qualified name and change on rename. Newly created packages, parts and actions also have a persistent `uniqueID` GUID in source metadata; this is separate from both internal IDs and SysML v2 API IDs. Before external sharing or editable JSON sheets, design an explicit mapping between source elements and stable API element IDs. Preserve server-assigned IDs on API import and avoid assuming the metadata GUID is an API `@id`.

A properties sheet is an array of SysML v2 API JSON element resources, with each resource carrying its metamodel `@type` and `@id` plus supported standard feature values. It is not a custom JSON envelope. The sheet includes exported element identity and a baseline value set. On import, verify all IDs/types and compare each edited field against the baseline. Apply only supported, unambiguous fields through source-span edits; reject conflicts atomically and preserve unknown fields without interpreting them. API JSON belongs to the SysML v2 API version pinned in `Interoperability-Profile.md`.

## WebView2 bridge

A narrow, versioned message protocol carries only model source, selected API resources, diagnostics, layout/view data, and user edit requests. Messages require known operation names, size limits, and input validation. Web content is served only from local packaged files under a virtual host mapping; no arbitrary remote page gets access to the native bridge.

## API service layers

Keep API client and server adapters outside the model parser. The API client consumes project/branch/commit and element resources. The server exposes an explicitly enabled loopback endpoint and a bounded subset compatible with the selected SysML v2 API transaction contract. OSLC Core service-provider discovery and linked resource descriptions are a distinct adapter; do not claim a domain profile until one is selected.
