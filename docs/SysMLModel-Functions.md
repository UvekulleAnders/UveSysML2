# SysMLModel Function Reference

`SysMLModel` is the source-backed model layer in the `SysMLCore` static library. It stores a SysML text document, parses a supported subset into elements and flows, and edits selected source spans. The parser is intentionally partial: it is not a complete SysML v2 parser or validator. Windows file access and identity generation are supplied by `SysMLWindowsServices.cpp`. The separate `Viewpoints` library supplies built-in view definitions and policies; `ModelEditCommands` applies those policies outside the parser.

## Public functions

| Function | Behavior |
|---|---|
| `NewModel()` | Clears the current path and creates an empty `UveSysML2` package, then parses it. |
| `LoadText(source)` | Replaces the in-memory SysML source and parses it. Returns `true`; it does not report semantic validation failures through its return value. |
| `Open(path, error)` | Reads a file as UTF-8, replaces the current source/path, and parses the document. Returns `false` with an error message if the file cannot be read or decoded. |
| `Save(path, error)` | Encodes the current source as UTF-8 and writes it to `path`. On success, updates the current path. |
| `Save(error)` | Writes to the current path. Fails if the model has not yet been saved to a path. |
| `AddPart()` | Inserts a uniquely named part definition and a usage typed by that definition into the current root package, then reparses. |
| `AddActionFlow()` | Inserts an action definition with two action steps and a `first … then …` succession, then reparses. |
| `AddToPackage(ownerId, actionFlow, error)` | Adds a part pair or action flow to an editable selected package. |
| `AddActionParameter(actionId)` | Adds a generated `in item input_N;` parameter to the selected action definition or action usage. Returns `false` when the ID is not a parsed action. |
| `AddPackage(parentId, error)` | Adds a uniquely named package inside a selected named package, converting a semicolon body to a block if necessary. Fails without editing when the parent or body is unsupported. |
| `CreatePort(ownerId, error)` | Adds a port to a part or action definition. For a typed usage, resolves its local definition and edits that definition instead. |
| `InstantiateDefinition(definitionId, createdId, error)` | Creates a usage of a part or action definition in its owning namespace. |
| `InstantiatePortDefinition(definitionId, ownerId, createdId, error)` | Creates a typed port under a part or action definition, resolving typed usage destinations to their definition. |
| `AddInterface(fromId, toId, error)` | Creates an owned interface connecting two ports under a common part or action definition. |
| `MoveElement(elementId, ownerId, idChanges, error)` | Moves a supported declaration to another owner if the operation is safe under the partial parser, returning ID remappings. |
| `AddView(viewpoint, viewId, error)` | Creates a view usage for a built-in viewpoint in the first root package. Installs the four built-in viewpoint and view definitions when needed; rejects conflicting definitions without changing the source. |
| `SetProperty(elementId, propertyKey, value, idChanges, error)` | Validates and edits a supported property in the source, reparses, and returns ID remappings when a name change changes the name-derived model ID. Editable properties currently include element `name`, definition `abstract`, and part-usage `type`. |
| `Source()` | Returns the current SysML source text. |
| `Path()` | Returns the current file path, or an empty path for an unsaved model. |
| `Elements()` | Returns parsed elements. Each includes its kind, name, qualified name, owner ID, source name range, and exposed properties. |
| `Imports()` | Returns package imports, their visibility, direct targets and resolved member IDs, or a diagnostic when resolution is unsupported or unsuccessful. |
| `Views()` | Returns recognized view usages, their IDs and built-in viewpoint kinds. |
| `Flows()` | Returns parsed succession and explicit flow/message relationships with source/target IDs, kind, and optional payload text. |
| `Interfaces()` | Returns recognized interface usages and their resolved port endpoints. |
| `Diagnostics()` | Returns parser diagnostics, including missing, invalid or duplicate identity metadata, unmatched braces, unsupported views and unresolved relationships. |

## Internal functions

| Function | Behavior |
|---|---|
| `Parse()` | Clears and rebuilds parsed elements, properties, flows, and diagnostics from the current source. Recognizes supported package, part, port, interface, action, directional parameter, succession, flow, message, and succession-flow forms. |
| `InsertIntoPackage(text)` | Inserts generated source into the located root package, or creates a root package if none is available. |
| `UniqueName(prefix, kind)` | Generates the next available `prefix_N` name for the specified element kind. |
| `Tokenize(source)` | Produces source-positioned tokens while skipping whitespace, comments, and quoted strings. |
| `ElementId(kind, qualifiedName)` | Constructs the current ID from element kind and qualified name. IDs are currently name-derived, not persistent GUIDs. |
| `IsSimpleName(value)` | Checks whether a value has the supported simple identifier form. |
| `IsQualifiedName(value)` | Checks a `::`-separated identifier used for a type reference. |
| `DecodeUtf8(text)` / `EncodeUtf8(text)` | Convert between UTF-8 file bytes and wide source text, reporting invalid encoding through exceptions handled by file operations. |
| `KindName(kind)` | Returns the textual label used in generated IDs and model properties. |

## Model records

- `ModelElementKind` distinguishes packages, parts, ports, interfaces, actions, action parameters, viewpoint definitions, view definitions and view usages.
- `ModelProperty` describes a property shown by the UI and records whether it is editable and which source span it occupies.
- `ModelFlow` stores relationship identity, name, source and target element IDs, flow kind, and payload text.
- `ModelImport` stores a direct member or namespace wildcard import and its open-file resolution result. `resolved` distinguishes an empty wildcard result from an unresolved import.

## Element identity

New packages, parts, actions, ports and interfaces created by the application receive distinct GUIDs in directly owned metadata. The generated top-level definition and an annotation have this form:

```sysml
metadata def UveElementIdentity { attribute uniqueID : String; }
package Example {
    @UveElementIdentity { uniqueID = "12345678-1234-1234-1234-123456789abc"; }
}
```

The read-only `uniqueID` property also supports this annotation on parsed port and interface definitions and usages. Existing elements are not assigned an ID when opened; missing IDs, invalid or repeated annotations, and duplicate GUIDs are reported. Copying an element copies its metadata, so duplicate IDs must be corrected manually. The parser recognizes the simple direct annotation shown above, not arbitrary metadata syntax or inherited metadata. A conflicting `UveElementIdentity` prevents creation rather than being overwritten; the application only reuses its exact generated top-level definition.

This GUID is a source attribute, not the application's internal element ID or a SysML API `@id`. Layouts and selection still use name-derived IDs and their existing rename remapping. Ports shown under a typed usage are read-only inherited projections of the definition's declarations: their `uniqueID` is the declaring port's ID, not a newly created ID.

## Package support and extension plan

The explorer shows element names and named packages, including nested packages and semicolon declarations. Original miniature symbols identify element kinds in the tree and toolbox; square and rounded outlines distinguish definitions and usages. These are application icons inspired by notation, not an official SysML icon set. Use the tree's chevrons to expand or collapse nodes with children; their state is retained during refresh for unchanged element IDs. Drag a toolbox item onto an owner in the tree or diagram to create it. Drag a tree definition into the diagram to instantiate it, or onto another owner in the tree to move it. Moves are refused when references, preceding comments, unsupported element kinds or ambiguous ownership prevent a safe source edit. Rename a package through Properties. Renaming is conservatively refused if its current name appears elsewhere in the source, because reference rewriting is not implemented. Package names must be supported simple identifiers.

Create ports by dropping the port tool on a part or action definition or usage, or by dropping a port definition onto one in a diagram. A typed usage's local definition is updated; unresolved or external types are rejected. In a **Static structure** or **Behaviour** view, drag a port's **Connect** handle (or its tree entry) onto another port to create an interface. The ports must share an owning part or action definition, directly or through locally typed usages. Lines show supported interfaces; select their labels or tree entries for Properties. Only direct, simple port features and simple `connect ... to ...` paths are resolved; full SysML typing, inherited features beyond these direct ports, imports, and interface compatibility are not validated.

Imports directly owned by a package or the root namespace appear in the explorer. Direct qualified member imports and `::*` namespace imports are resolved against parsed elements in the open file only. Wildcard imports expose directly owned visible members, not descendants or transitive imports; private and protected members are conservatively excluded outside their owning namespace. A tooltip lists resolved members or explains why an import is unresolved. Import resolution does not yet bind type references, re-export public imports, or validate full SysML visibility semantics. Unsupported `all`, recursive and filtered imports are reported rather than resolved. External and standard-library imports remain unresolved; opening a file does not scan other files.

To extend support:

1. Replace token heuristics with a grammar-aware, source-positioned parser; cover anonymous packages, short and quoted names, metadata and malformed input with conformance fixtures.
2. Introduce explicit namespace membership and name-resolution models, then implement aliases, recursive and filtered imports, re-exports, protected visibility, ambiguity and cycles against the SysML/KerML specifications.
3. Add an explicit project/library configuration and multi-file index before resolving external imports, while keeping only one document open for editing. Surface diagnostics and refresh resolution when indexed files change.
4. Implement reference-aware, atomic rename and package editing with stable identities and round-trip tests before enabling broader refactoring.

## Viewpoints and views

Select one of the four viewpoints and choose **Create View**. This inserts the built-in `UveViewpoints` package, containing four `viewpoint def` and corresponding `view def` declarations, into the first root package if not already present. A new named `view` usage references the selected definition. The generated definitions must remain unchanged for the application to recognize them; a conflicting or modified library is reported instead of overwritten.

The centre diagram is empty when **No view** is selected, including for a new model; create or select a recognized view to display its elements. The model explorer remains available. Rules in `BuiltinViewpoints()` determine which existing model elements appear and which toolbox commands are enabled. Static structure and behaviour show ports and interfaces; part relationships shows parts, activity relationships shows actions and flows, and behaviour additionally shows action parameters. Other part relationship edges are not currently parsed or rendered. Flows with missing or excluded endpoints are reported rather than invented.

Each viewpoint also specifies whether dropping a part or action definition onto its diagram creates a model usage or is unavailable. Views do not yet support view-local instances or explicit membership; the current allowed definition drops create actual model usages.

The rule-driven projection is application behavior, not a SysML `expose` or `filter` expression: exported SysML view usages do not encode the automatically displayed membership. The parser does not resolve arbitrary user-defined view definitions, imports, or full SysML viewpoint semantics.

To extend support, add modeled relationship kinds and endpoint resolution before enabling their diagram and toolbox rules. Replace the fixed catalog with validated, user-defined rules only after the parser can resolve their SysML definitions and represent view membership explicitly.

Positions and the active view are stored separately in the `.uveviews.json` sidecar, independently for each view. Saving the model writes both the source and sidecar; **Save View** writes only the sidecar. Version 1 layout files migrate to version 2 with their legacy positions retained under the unselected-view key; these positions are not shown in a named view. Invalid or unknown-version sidecars are not overwritten. IDs are name-derived; in-application renames remap layouts, but external renames cannot be reliably matched.

## Current limitations

- Parsing covers only a small subset of SysML v2 and does not provide complete grammar, type checking, or semantic validation.
- `first … then …` is currently represented as a succession flow. Explicit flow/message parsing expects simple named endpoints and does not fully resolve dotted feature chains.
- Parameter direction and type are parsed for display, but only adding a generated input item parameter is supported as a model operation.
- Element IDs are derived from kind and qualified name and therefore may change when names change.
- `ModelFlow` currently exposes binary endpoints; this aligns with SysML flow's source/target structure, not the separate generalized one-to-many relationship concept.
