# Cytoscape.js Suggestions for UveSysML2

Cytoscape.js could provide an interactive graph canvas for visualizing SysML relationships. It complements the native WinUI TreeView: the tree is useful for browsing package ownership, while Cytoscape is better suited to exploring connections and arranging diagrams.

## Potential uses

- Represent model elements as nodes: parts, actions, ports, and other supported element types.
- Represent relationships as edges: flows, successions, interfaces, and optionally ownership.
- Apply viewpoints as filters so diagrams show only the element types and relationships relevant to the selected view.
- Use graph layouts: hierarchical layouts for action flows, compound/grouped layouts for package or part ownership, and force-directed layouts for relationship exploration.
- Synchronize selection between Cytoscape, the TreeView, and the Properties pane.
- Support editing interactions such as dragging nodes to arrange a diagram, connecting ports to create interfaces, and dragging definitions into a view to instantiate usages.
- Improve exploration of larger models with search, filtering, highlighting, and neighborhood focus.

## Suggested integration

Keep the model, parsing, editing, and persistence in C++. Use Cytoscape.js for rendering and graph interaction inside WebView2. Exchange graph data as JSON using stable model element IDs, and route user actions from the WebView back to the existing model-edit APIs. Initially, retain the native TreeView and Properties pane rather than replacing them.

## Tradeoffs

This adds integration complexity: WebView2 requires a C++/JavaScript bridge, and graph changes must stay synchronized with the source model. Cytoscape.js is most useful if the canvas needs richer graph layouts and relationship-focused interactions; for small diagrams, the existing native canvas may be sufficient.
