# Interoperability Profile

## SysML v2 API baseline

The initial integration targets Systems Modeling API and Services OpenAPI version 1.0, using the official Systems-Modeling API Services repository as the executable reference: <https://github.com/Systems-Modeling/SysML-v2-API-Services> (`public/docs/openapi.json`). This is an API/platform profile, not a claim that the desktop editor implements all SysML v2 semantics.

The API organizes model data under projects, branches, and commits. Element read operations use routes such as:

- `GET /projects/{projectId}/commits/{commitId}/elements`
- `GET /projects/{projectId}/commits/{commitId}/elements/{elementId}`
- `GET /projects/{projectId}/commits/{commitId}/roots`

The API JSON element representation is the interchange format for a selected model properties sheet. It uses metamodel resource fields such as `@type`, `@id`, `name`, `owner`, `ownedRelationship`, `ownedElement`, and typed feature/relationship properties as appropriate to the metaclass. Exports must retain server element IDs and metaclass identity. Do not invent a separate `properties` wrapper or confuse the API element JSON with SysML textual notation.

For write/import, use the standard API change/commit transaction rather than assuming a `PUT` element endpoint. The adapter must first obtain and pin the exact API release's transaction schemas and server behavior, then apply edits through its supported change/commit process. The initial local model bridge may merge only properties it can safely represent in its source-backed subset; unsupported API fields are preserved in the exported document and not silently discarded.

## OSLC Core 3.0 profile

OSLC is treated as an independent linked-data integration layer based on the OSLC Core 3.0 specifications: <https://github.com/oslc-op/oslc-specs/tree/master/specs/core>.

The first interoperability surface is limited to OSLC Core discovery and links for SysML model resources: expose a discoverable ServiceProviderCatalog/ServiceProvider and a service description; provide stable resource URIs; support OSLC Core headers and linked-data representations required by the chosen Core profile. Query and resource creation are not claimed until a domain-specific resource shape and creation/query contract are selected.

This is not a full OSLC domain implementation. No OSLC domain profile is selected yet; authentication, OAuth, delegated UI, and writable OSLC creation factories remain out of scope until a domain and security model are agreed.

## Security and deployment

- The embedded server is disabled by default and binds to loopback only when explicitly enabled.
- It must not expose write operations to remote hosts without authentication and authorization.
- Client connections use explicit endpoint configuration; credentials must not be stored in plaintext or sent to arbitrary origins.
- The Monaco/Cytoscape/ELK assets are local, pinned build inputs, not runtime CDN dependencies.

## References and limits

- SysML v2 API Services OpenAPI reference: <https://github.com/Systems-Modeling/SysML-v2-API-Services/blob/master/public/docs/openapi.json>
- OSLC Core specifications and discovery: <https://github.com/oslc-op/oslc-specs/tree/master/specs/core>
- The API implementation and standard evolve. Recheck OpenAPI version, metamodel JSON schemas, commit/change routes, and response semantics before enabling server writes or claiming conformance.
